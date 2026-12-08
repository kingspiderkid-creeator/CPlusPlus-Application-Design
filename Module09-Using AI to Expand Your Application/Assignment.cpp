// FEATURE: Smart Input Assistant
// When the validator rejects an entry, an AI service tries to work out what the
// user meant and proposes a corrected value. The user confirms with y/n.
//
// ARCHITECTURE (the important part)
//
//   user text --> [Validator] --valid--> accepted
//                     |
//                   invalid
//                     v
//              [IAiService::suggest]   <-- mock now, real LLM call later
//                     v
//              [Validator again]       <-- AI output is never trusted
//                     v
//              "Did you mean X?"  --y--> accepted
//                                 --n--> re-prompt with the original error
//
// The validators stay the single source of truth. The AI only proposes; it can
// never push a value into the program that the validator would reject.
//
// To go live: write a class `LlmService : IAiService` whose suggest() sends
// {field, raw text, today's date} to an LLM API with a prompt such as
// "Return JSON {value, reason, confidence} or null", parses the reply, and
// returns it. Nothing else in the program changes.
//
// Build:  g++ -std=c++17 -Wall -Wextra -o ai_assist ai_assist_prototype.cpp
// Run:    ./ai_assist [--today YYYY-MM-DD]     (--today makes demos repeatable)

#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <optional>
#include <functional>
#include <map>
#include <ctime>
#include <climits>
#include <cctype>
#include <stdexcept>
#include <iomanip>
using namespace std;

// ============================================================ basic helpers

string trim(const string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace(static_cast<unsigned char>(s[a]))) a++;
    while (b > a && isspace(static_cast<unsigned char>(s[b - 1]))) b--;
    return s.substr(a, b - a);
}

string lower(string s) {
    for (auto& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}

vector<string> splitWords(const string& s) {
    istringstream iss(s);
    vector<string> v;
    string w;
    while (iss >> w) v.push_back(w);
    return v;
}

bool toInt(const string& s, int& out) {
    if (s.empty() || s.size() > 9) return false;
    for (unsigned char c : s) if (!isdigit(c)) return false;
    out = stoi(s);
    return true;
}

string readLine(const string& prompt) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) throw runtime_error("Input ended before a valid value was entered.");
    return trim(line);
}

// ============================================================ dates

struct Date { int y, m, d; };

bool isLeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0); }

int daysInMonth(int y, int m) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return (m == 2 && isLeapYear(y)) ? 29 : days[m - 1];
}

bool validYMD(int y, int m, int d) {
    return y >= 1900 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= daysInMonth(y, m);
}

// Days since 1970-01-01 (Howard Hinnant's civil-date algorithms).
long long daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - static_cast<int>(era) * 400;
    int doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

Date civilFromDays(long long z) {
    z += 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    int doe = static_cast<int>(z - era * 146097);
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = yoe + static_cast<int>(era) * 400;
    int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int mp = (5 * doy + 2) / 153;
    int d = doy - (153 * mp + 2) / 5 + 1;
    int m = mp < 10 ? mp + 3 : mp - 9;
    return {y + (m <= 2), m, d};
}

int weekdayOf(long long days) { return static_cast<int>(((days % 7) + 7 + 4) % 7); }  // 0 = Sunday

string formatDate(const Date& dt) {
    ostringstream o;
    o << setfill('0') << setw(4) << dt.y << '-' << setw(2) << dt.m << '-' << setw(2) << dt.d;
    return o.str();
}

Date todayLocal() {
    time_t t = time(nullptr);
    tm* lt = localtime(&t);
    return {lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday};
}

// ============================================================ validators
// Each returns "" when valid, otherwise a user-facing error message.

string validateName(const string& raw) {
    string name = trim(raw);
    if (name.empty()) return "the name cannot be empty. Please enter at least one letter.";
    if (name.size() > 50) return "the name is too long (" + to_string(name.size()) + " characters). Maximum is 50.";
    bool hasLetter = false, bad = false;
    for (unsigned char c : name) {
        if (isalpha(c)) hasLetter = true;
        else if (!(c == ' ' || c == '-' || c == '\'')) bad = true;
    }
    if (bad) return "names may only contain letters, spaces, hyphens (-) and apostrophes (').";
    if (!hasLetter) return "the name must contain at least one letter.";
    return "";
}

string validatePositive(const string& raw) {
    string s = trim(raw);
    if (s.empty()) return "nothing was entered. Please type a whole number greater than 0.";
    istringstream iss(s);
    long long v;
    char extra;
    if (!(iss >> v) || (iss >> extra)) return "\"" + s + "\" is not a whole number. Example: 25";
    if (v <= 0) return to_string(v) + " is not positive. Please enter a number greater than 0.";
    if (v > INT_MAX) return "that number is too large. The maximum allowed is " + to_string(INT_MAX) + ".";
    return "";
}

string validateDate(const string& raw) {
    string s = trim(raw);
    if (s.empty()) return "the date cannot be empty. Use YYYY-MM-DD, e.g. 2026-12-07.";
    bool ok = s.size() == 10 && s[4] == '-' && s[7] == '-';
    for (size_t i = 0; ok && i < s.size(); i++)
        if (i != 4 && i != 7 && !isdigit(static_cast<unsigned char>(s[i]))) ok = false;
    if (!ok) return "\"" + s + "\" is not in the format YYYY-MM-DD (example: 2026-12-07).";
    int y = stoi(s.substr(0, 4)), m = stoi(s.substr(5, 2)), d = stoi(s.substr(8, 2));
    if (y < 1900 || y > 2100) return "the year must be between 1900 and 2100.";
    if (m < 1 || m > 12) return "the month must be between 01 and 12 (you entered " + to_string(m) + ").";
    int maxDay = daysInMonth(y, m);
    if (d < 1 || d > maxDay)
        return "day must be between 01 and " + to_string(maxDay) + " for " + s.substr(0, 7) + " (you entered " + to_string(d) + ").";
    return "";
}

// ============================================================ AI service interface

enum class Field { Name, Age, Date };

struct Suggestion {
    string value;       // corrected value, in the format the validator expects
    string reason;      // plain-language explanation shown to the user
    double confidence;  // 0..1, shown to the user
};

class IAiService {
public:
    virtual ~IAiService() = default;
    virtual optional<Suggestion> suggest(Field field, const string& raw, const Date& today) = 0;
};

// ============================================================ MOCK AI backend
// Rule-based stand-in for an LLM. It handles the same kinds of messy input a
// real model would, but deterministically, so it works offline and can be tested.

class MockAiService : public IAiService {
public:
    optional<Suggestion> suggest(Field field, const string& raw, const Date& today) override {
        switch (field) {
            case Field::Name: return suggestName(raw);
            case Field::Age:  return suggestAge(raw);
            case Field::Date: return suggestDate(raw, today);
        }
        return nullopt;
    }

private:
    // ---------- names: strip stray characters, fix spacing and capitalization
    static string titleCase(const string& s) {
        string out;
        bool up = true;
        for (unsigned char c : s) {
            out += static_cast<char>(up ? toupper(c) : tolower(c));
            up = (c == ' ' || c == '-' || c == '\'');
        }
        return out;
    }

    optional<Suggestion> suggestName(const string& raw) {
        string cleaned;
        bool lastSpace = true;
        for (unsigned char c : raw) {
            char out = 0;
            if (isalpha(c) || c == '-' || c == '\'') out = static_cast<char>(c);
            else if (isspace(c) || c == '_' || c == '.') out = ' ';
            else continue;  // digits and symbols are dropped
            if (out == ' ') { if (lastSpace) continue; lastSpace = true; }
            else lastSpace = false;
            cleaned += out;
        }
        cleaned = trim(cleaned);
        bool hasAlpha = false, hasLo = false, hasUp = false;
        for (unsigned char c : cleaned) {
            if (isalpha(c)) hasAlpha = true;
            if (islower(c)) hasLo = true;
            if (isupper(c)) hasUp = true;
        }
        if (!hasAlpha) return nullopt;
        if (!(hasLo && hasUp)) cleaned = titleCase(cleaned);  // keep mixed case like "McDonald"
        if (cleaned == trim(raw)) return nullopt;
        return Suggestion{cleaned, "Removed characters that aren't allowed in names and tidied the capitalization", 0.70};
    }

    // ---------- age / number: "thirty five", "forty-two", "25 years old"
    optional<Suggestion> suggestAge(const string& raw) {
        static const map<string, int> units = {
            {"zero",0},{"one",1},{"two",2},{"three",3},{"four",4},{"five",5},{"six",6},{"seven",7},
            {"eight",8},{"nine",9},{"ten",10},{"eleven",11},{"twelve",12},{"thirteen",13},
            {"fourteen",14},{"fifteen",15},{"sixteen",16},{"seventeen",17},{"eighteen",18},{"nineteen",19}};
        static const map<string, int> tens = {
            {"twenty",20},{"thirty",30},{"forty",40},{"fifty",50},{"sixty",60},
            {"seventy",70},{"eighty",80},{"ninety",90}};

        string s = lower(trim(raw));
        if (s.empty() || s[0] == '-') return nullopt;  // never "fix" a negative into a positive
        for (auto& c : s) if (c == '-') c = ' ';
        vector<string> t = splitWords(s);

        // strip a trailing unit such as "years old", "yrs", "years"
        static const vector<string> suffixes = {"years old", "year old", "years", "year", "yrs", "yr", "y/o"};
        for (const auto& suf : suffixes) {
            vector<string> sw = splitWords(suf);
            if (t.size() > sw.size() && vector<string>(t.end() - sw.size(), t.end()) == sw) {
                t.resize(t.size() - sw.size());
                break;
            }
        }
        if (t.empty()) return nullopt;

        int n;
        if (t.size() == 1 && toInt(t[0], n) && n > 0)
            return Suggestion{to_string(n), "Took the number from \"" + trim(raw) + "\"", 0.90};

        int total = 0;
        for (const auto& w : t) {
            if (units.count(w)) total += units.at(w);
            else if (tens.count(w)) total += tens.at(w);
            else return nullopt;
        }
        if (total <= 0) return nullopt;
        return Suggestion{to_string(total), "Read \"" + trim(raw) + "\" as the number " + to_string(total), 0.90};
    }

    // ---------- dates: relative phrases, month names, M/D/YYYY, etc.
    static optional<int> monthFromName(const string& w) {
        static const map<string, int> m = {
            {"january",1},{"jan",1},{"february",2},{"feb",2},{"march",3},{"mar",3},{"april",4},{"apr",4},
            {"may",5},{"june",6},{"jun",6},{"july",7},{"jul",7},{"august",8},{"aug",8},
            {"september",9},{"sept",9},{"sep",9},{"october",10},{"oct",10},{"november",11},{"nov",11},
            {"december",12},{"dec",12}};
        auto it = m.find(w);
        return it == m.end() ? nullopt : optional<int>(it->second);
    }

    static optional<int> weekdayFromName(const string& w) {
        static const map<string, int> m = {
            {"sunday",0},{"sun",0},{"monday",1},{"mon",1},{"tuesday",2},{"tue",2},{"tues",2},
            {"wednesday",3},{"wed",3},{"thursday",4},{"thu",4},{"thur",4},{"thurs",4},
            {"friday",5},{"fri",5},{"saturday",6},{"sat",6}};
        auto it = m.find(w);
        return it == m.end() ? nullopt : optional<int>(it->second);
    }

    static string stripOrdinal(const string& w) {  // "7th" -> "7"
        if (w.size() > 2) {
            string tail = w.substr(w.size() - 2);
            if (tail == "st" || tail == "nd" || tail == "rd" || tail == "th") return w.substr(0, w.size() - 2);
        }
        return w;
    }

    static Suggestion fromDays(long long days, const string& why, double conf) {
        return Suggestion{formatDate(civilFromDays(days)), why, conf};
    }

    optional<Suggestion> suggestDate(const string& raw, const Date& today) {
        string s = lower(trim(raw));
        if (s.empty()) return nullopt;
        long long t = daysFromCivil(today.y, today.m, today.d);

        if (s == "today")     return fromDays(t,     "Interpreted \"today\" using today's date", 0.95);
        if (s == "tomorrow")  return fromDays(t + 1, "Interpreted \"tomorrow\" using today's date", 0.95);
        if (s == "yesterday") return fromDays(t - 1, "Interpreted \"yesterday\" using today's date", 0.95);

        // purely numeric with separators: 12/7/2026, 2026.12.07, 7-12-26 ...
        bool numericSep = true;
        for (unsigned char c : s) if (!(isdigit(c) || c == '/' || c == '.' || c == '-')) numericSep = false;
        if (numericSep) {
            vector<string> parts;
            string cur;
            for (char c : s) {
                if (c == '/' || c == '.' || c == '-') { parts.push_back(cur); cur.clear(); }
                else cur += c;
            }
            parts.push_back(cur);
            int a, b, c;
            if (parts.size() != 3 || !toInt(parts[0], a) || !toInt(parts[1], b) || !toInt(parts[2], c)) return nullopt;

            int y, m, d;
            string why;
            double conf;
            if (parts[0].size() == 4) {
                y = a; m = b; d = c; conf = 0.90;
                why = "Reordered the parts into year-month-day";
            } else {
                y = c;
                if (parts[2].size() == 2) { y += 2000; conf = 0.60; }
                else if (parts[2].size() == 4) conf = 0.80;
                else return nullopt;
                if (a > 12 && b <= 12) { d = a; m = b; why = "Read as day/month/year because the first number is above 12"; }
                else { m = a; d = b; why = "Read as month/day/year (US order)"; conf = (b <= 12 ? conf - 0.10 : conf); }
                if (parts[2].size() == 2) why += ", and assumed the 2000s for the 2-digit year";
            }
            if (!validYMD(y, m, d)) return nullopt;
            return Suggestion{formatDate({y, m, d}), why, conf};
        }

        // word forms
        for (auto& c : s) if (c == ',') c = ' ';
        vector<string> w = splitWords(s);
        int n;

        auto isDayUnit = [](const string& u) { return u == "day" || u == "days"; };
        auto isWeekUnit = [](const string& u) { return u == "week" || u == "weeks"; };

        if (w.size() == 3 && w[0] == "in" && toInt(w[1], n) && (isDayUnit(w[2]) || isWeekUnit(w[2]))) {
            long long delta = isWeekUnit(w[2]) ? 7LL * n : n;
            return fromDays(t + delta, "Counted " + to_string(delta) + " days forward from today", 0.90);
        }
        if (w.size() == 3 && w[2] == "ago" && toInt(w[0], n) && (isDayUnit(w[1]) || isWeekUnit(w[1]))) {
            long long delta = isWeekUnit(w[1]) ? 7LL * n : n;
            return fromDays(t - delta, "Counted " + to_string(delta) + " days back from today", 0.90);
        }

        // "friday", "next friday", "this friday": the next one strictly after today
        if (!w.empty() && w.size() <= 2) {
            bool prefixOk = w.size() == 1 || w[0] == "next" || w[0] == "this" || w[0] == "on";
            auto wd = weekdayFromName(w.back());
            if (prefixOk && wd) {
                int diff = (*wd - weekdayOf(t) + 7) % 7;
                if (diff == 0) diff = 7;
                return fromDays(t + diff, "Picked the next " + w.back() + " after today", 0.80);
            }
        }

        // "dec 7 2026", "7 december 2026", "december 7th" (year defaults to this one)
        if (w.size() == 2 || w.size() == 3) {
            optional<int> mo;
            int day = 0, year = today.y;
            bool haveDay = false;
            if ((mo = monthFromName(w[0]))) haveDay = toInt(stripOrdinal(w[1]), day);
            else if ((mo = monthFromName(w[1]))) haveDay = toInt(stripOrdinal(w[0]), day);
            if (mo && haveDay) {
                bool yearGiven = w.size() == 3;
                if (yearGiven && !(toInt(w[2], year) && w[2].size() == 4)) return nullopt;
                if (!validYMD(year, *mo, day)) return nullopt;
                return Suggestion{formatDate({year, *mo, day}),
                                  yearGiven ? "Converted the month name to a number"
                                            : "Converted the month name and assumed the current year",
                                  yearGiven ? 0.90 : 0.75};
            }
        }
        return nullopt;
    }
};

// ============================================================ assisted input loop

string getWithAssist(const string& prompt, Field field, IAiService& ai, const Date& today,
                     const function<string(const string&)>& validate) {
    while (true) {
        string raw = readLine(prompt);
        string err = validate(raw);
        if (err.empty()) return raw;

        cout << "Error: " << err << "\n";

        optional<Suggestion> sug = ai.suggest(field, raw, today);
        // Never trust AI output: the suggestion must pass the same validator.
        if (sug && validate(sug->value).empty()) {
            cout << "  Assistant: did you mean \"" << sug->value << "\"?\n"
                 << "  (" << sug->reason << "; confidence " << static_cast<int>(sug->confidence * 100 + 0.5) << "%)\n";
            while (true) {
                string a = lower(readLine("  Use this suggestion? (y/n): "));
                if (a == "y" || a == "yes") return sug->value;
                if (a == "n" || a == "no") break;
                cout << "  Please answer y or n.\n";
            }
        }
    }
}

int main(int argc, char** argv) {
    Date today = todayLocal();
    for (int i = 1; i + 1 < argc; i++) {
        if (string(argv[i]) == "--today") {
            string v = argv[i + 1];
            if (validateDate(v).empty())
                today = {stoi(v.substr(0, 4)), stoi(v.substr(5, 2)), stoi(v.substr(8, 2))};
        }
    }

    MockAiService ai;  // swap for a real LLM-backed IAiService when available
    cout << "[Smart Input Assistant - mock AI backend; today is " << formatDate(today) << "]\n\n";

    try {
        string name = getWithAssist("Enter your name: ", Field::Name, ai, today, validateName);
        string age  = getWithAssist("Enter your age: ", Field::Age, ai, today, validatePositive);
        string date = getWithAssist("Enter a date (YYYY-MM-DD): ", Field::Date, ai, today, validateDate);

        cout << "\nAccepted:\n  Name: " << name << "\n  Age:  " << age << "\n  Date: " << date << "\n";
    } catch (const exception& e) {
        cerr << "\n" << e.what() << "\n";
        return 1;
    }
    return 0;
}
