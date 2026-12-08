#include <iostream>
#include <string>
#include <sstream>
#include <climits>
#include <cctype>
#include <stdexcept>
using namespace std;

// ---------- helpers ----------

string trim(const string& s) {
    size_t start = 0;
    while (start < s.size() && isspace(static_cast<unsigned char>(s[start]))) start++;
    size_t end = s.size();
    while (end > start && isspace(static_cast<unsigned char>(s[end - 1]))) end--;
    return s.substr(start, end - start);
}

// Reads one full line. Throws if input has ended (Ctrl+D / Ctrl+Z or piped input ran out),
// so the retry loops below can never spin forever.
string readLine(const string& prompt) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) {
        throw runtime_error("Input ended before a valid value was entered.");
    }
    return trim(line);
}

bool isLeapYear(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int daysInMonth(int year, int month) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeapYear(year)) return 29;
    return days[month - 1];
}

// ---------- validated input ----------

// Whole number greater than zero.
int getPositiveNumber(const string& prompt = "Enter a positive number: ") {
    while (true) {
        string line = readLine(prompt);

        if (line.empty()) {
            cout << "Error: nothing was entered. Please type a whole number greater than 0.\n";
            continue;
        }

        istringstream iss(line);
        long long value;
        char extra;
        if (!(iss >> value) || (iss >> extra)) {
            cout << "Error: \"" << line << "\" is not a whole number. Example of valid input: 25\n";
            continue;
        }
        if (value <= 0) {
            cout << "Error: " << value << " is not positive. Please enter a number greater than 0.\n";
            continue;
        }
        if (value > INT_MAX) {
            cout << "Error: that number is too large. The maximum allowed is " << INT_MAX << ".\n";
            continue;
        }
        return static_cast<int>(value);
    }
}

// Non-empty name: letters, spaces, hyphens, apostrophes; at most 50 characters.
string getName(const string& prompt = "Enter a name: ") {
    while (true) {
        string name = readLine(prompt);

        if (name.empty()) {
            cout << "Error: the name cannot be empty. Please enter at least one letter.\n";
            continue;
        }
        if (name.size() > 50) {
            cout << "Error: the name is too long (" << name.size() << " characters). Maximum is 50.\n";
            continue;
        }

        bool hasLetter = false, badChar = false;
        for (unsigned char c : name) {
            if (isalpha(c)) hasLetter = true;
            else if (!(c == ' ' || c == '-' || c == '\'')) badChar = true;
        }
        if (badChar) {
            cout << "Error: names may only contain letters, spaces, hyphens (-) and apostrophes (').\n";
            continue;
        }
        if (!hasLetter) {
            cout << "Error: the name must contain at least one letter.\n";
            continue;
        }
        return name;
    }
}

// Date in YYYY-MM-DD format, checked against the real calendar (including leap years).
string getDate(const string& prompt = "Enter a date (YYYY-MM-DD): ") {
    while (true) {
        string s = readLine(prompt);

        if (s.empty()) {
            cout << "Error: the date cannot be empty. Use the format YYYY-MM-DD, e.g. 2026-12-07.\n";
            continue;
        }

        bool formatOk = s.size() == 10 && s[4] == '-' && s[7] == '-';
        for (size_t i = 0; formatOk && i < s.size(); i++) {
            if (i == 4 || i == 7) continue;
            if (!isdigit(static_cast<unsigned char>(s[i]))) formatOk = false;
        }
        if (!formatOk) {
            cout << "Error: \"" << s << "\" is not in the format YYYY-MM-DD (example: 2026-12-07).\n";
            continue;
        }

        int year  = stoi(s.substr(0, 4));
        int month = stoi(s.substr(5, 2));
        int day   = stoi(s.substr(8, 2));

        if (year < 1900 || year > 2100) {
            cout << "Error: the year must be between 1900 and 2100.\n";
            continue;
        }
        if (month < 1 || month > 12) {
            cout << "Error: the month must be between 01 and 12 (you entered " << month << ").\n";
            continue;
        }
        int maxDay = daysInMonth(year, month);
        if (day < 1 || day > maxDay) {
            cout << "Error: day must be between 01 and " << maxDay
                 << " for " << s.substr(0, 7) << " (you entered " << day << ").\n";
            continue;
        }
        return s;
    }
}

// ---------- demo ----------

int main() {
    try {
        string name = getName("Enter your name: ");
        int age     = getPositiveNumber("Enter your age: ");
        string date = getDate("Enter a date (YYYY-MM-DD): ");

        cout << "\nAccepted:\n"
             << "  Name: " << name << "\n"
             << "  Age:  " << age  << "\n"
             << "  Date: " << date << "\n";
    } catch (const exception& e) {
        cerr << "\n" << e.what() << "\n";
        return 1;
    }
    return 0;
}
