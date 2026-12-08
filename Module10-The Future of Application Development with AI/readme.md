Future of My Application (2031)
Where it is today: a command-line input tool. It validates names, numbers and dates, and a mock AI assistant suggests corrections that the user confirms.
Where it could be in five years: a small input-handling service used by other apps. It runs on a real AI model, supports many languages and regions, and has an audit trail for every correction it suggests.
Three tasks AI could automate
1. Generating and updating tests
• AI could write edge-case tests, such as leap days, unusual date formats, very long names and non-Latin scripts. It could rerun them whenever a rule changes.
• This suits AI because it is repetitive, high-volume and easy to check. A test either passes or fails.
2. Understanding messier and more varied input
• The mock assistant only knows the patterns I hand-coded. A live model could handle many languages and phrasings ("el próximo viernes", "3rd of Dec") without a new rule for each.
• This suits AI because the number of ways people write dates and numbers is too large to list by hand, and users still confirm every suggestion.
3. Routine maintenance and log analysis
• AI could upgrade compilers and libraries, keep documentation in sync with the code, and read rejection logs. For example, it could notice that many users keep typing dates in one format the validator doesn't accept.
• This suits AI because it is pattern-finding work that developers rarely have time for, and its output is a proposal that a human reviews.
Two tasks humans should keep
1. Deciding what counts as valid
• My current name rule only allows plain English letters, so it would reject real names like José or Nguyễn. This is a policy mistake, not a coding bug. A person should decide who gets locked out and what trade-offs are acceptable.
• AI can propose rules, but it can't be accountable for who they exclude, so developers must own this decision.
2. Security, privacy and final approval
• Developers must decide what user text is sent to an outside AI service, how long it is kept, and whether users have consented. They must also review any AI-written code before it ships.
• The current design is a good start: the validator is the authority, the AI only suggests, and the user confirms. A human must keep that boundary in place, because someone has to answer when something goes wrong.
Why this split
AI should take on work that is repetitive, easy to verify and low-risk if wrong. Humans should keep work that involves judgment about people, fairness, privacy and accountability. Over five years, AI will probably take on more of the first kind. The second kind should stay human, because AI can't be held responsible for its own decisions.
