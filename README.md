# Student Report Card Generator

A C++ command-line application for recording student marks, calculating grades, and generating printable text reports. It is designed for learning object-oriented C++ and for managing a small set of student records locally.

[Features](#features) · [How it works](#how-it-works) · [Data storage](#data-storage) · [Setup](#setup) · [Export a report](#export-a-report-card) · [Verification](#testing-and-verification) · [Troubleshooting](#troubleshooting)

## Project overview

Enter student and subject details once, then use the same records to update marks, find students, compare overall results, and generate report cards. The app runs in a single terminal session and keeps its records in a file between runs. Its scope is a local, single-user workflow.

## Features

| Menu | Action and input | Output or effect | Implementation |
| --- | --- | --- | --- |
| **1** | Add a student. Enter a unique roll number, name, age, course, subject count, and each subject's name, maximum marks, and marks earned. | Adds the student to the roster for the session. Roll numbers must be positive and unique. Age must be 1–150, required text fields must be nonblank, subject counts and maximum marks must be positive, and subject names must be unique within a student. | [`StudentManager::addStudent`](StudentReportCard.cpp#L642) |
| **2** | List all students. | Shows roll number, name, age, course, overall percentage, grade, and the student count. | [`StudentManager::showAll`](StudentReportCard.cpp#L687) |
| **3** | Enter a roll number to generate a report. Choose TXT, PDF, JSON, all formats, or cancel. | Displays subject marks, percentages and grades, plus the overall total, percentage, grade, and pass/fail result. Exports write the selected `ReportCard_<roll>.txt`, `.pdf`, and/or `.json` files. | [`StudentManager::generateReport`](StudentReportCard.cpp#L700) |
| **4** | Enter a roll number, exact subject name, and new marks. | Updates the first matching subject for that student. Non-finite marks or marks outside the subject's allowed range are rejected and can be retried. | [`StudentManager::updateMarks`](StudentReportCard.cpp#L745) |
| **5** | Enter all or part of a name. | Prints matching students using a case-insensitive substring search. | [`StudentManager::searchByName`](StudentReportCard.cpp#L780) |
| **6** | Open the rank list. | Prints the roster in descending order of overall percentage without changing its stored order. | [`StudentManager::rankList`](StudentReportCard.cpp#L795) |
| **7** | Enter a roll number to delete a student. | Removes that record from the session. Previously exported reports remain separate files. | [`StudentManager::deleteStudent`](StudentReportCard.cpp#L767) |
| **0** | Save and exit. | Rewrites `students.dat` with the current roster and closes the program. | [`main`](StudentReportCard.cpp#L822) |

## How it works

```mermaid
flowchart TD
    Start["Launch the program"] --> Init["main creates StudentManager"]
    Init --> Existing{"Data file status"}
    Existing -->|Missing| Empty["Start with an empty roster"]
    Existing -->|Present| Load["Validate and load every record"]
    Existing -->|Inaccessible| Error["Report error and exit without saving"]
    Load --> Valid{"All records valid?"}
    Valid -->|No| Error
    Valid -->|Yes| Menu["Display the numbered menu"]
    Empty --> Menu
    Menu --> Choice{"Read menu choice"}
    Choice -->|"Invalid input or option"| Retry["Show a message and prompt again"]
    Retry --> Menu
    Choice -->|"1, 4, or 7"| Change["Read details and check roll number or marks"]
    Change --> Result["Apply the change or show an error"]
    Result --> Menu
    Choice -->|"2, 5, or 6"| View["Display roster, search matches, or rankings"]
    View --> Menu
    Choice -->|"3"| Report["Look up the roll number"]
    Report --> Found{"Student found?"}
    Found -->|No| Menu
    Found -->|Yes| Print["Print report and display export menu"]
    Print --> Export{"Select report format"}
    Export -->|TXT, PDF, JSON, or all| File["Safely write selected report files"]
    Export -->|Cancel| Menu
    File --> Menu
    Choice -->|"0 or input closed"| Save["Back up and safely replace students.dat"]
    Save --> Saved{"Saved successfully?"}
    Saved -->|Yes| Exit["Report success and exit"]
    Saved -->|No| Error
```

### Code structure and grading

The main application code lives in [`StudentReportCard.cpp`](StudentReportCard.cpp). The `main` loop routes menu choices to `StudentManager`, which owns an in-memory vector of students and handles storage. `Person` provides a common name and age interface. `Student` extends it with a roll number, course, and subjects, calculates grades, and provides the student record format. `Subject` stores marks and checks their range. `ReportCard` writes the same report format to the console or to a file.

Overall percentage is `100 × total marks earned ÷ total maximum marks`. A subject's percentage uses its own marks and maximum. Maximum marks must be finite and positive.

| Percentage | ≥ 90 | ≥ 80 | ≥ 70 | ≥ 60 | ≥ 50 | < 50 |
| --- | --- | --- | --- | --- | --- | --- |
| Grade | A+ | A | B | C | D | F |

Pass/fail is calculated separately from the letter grade. A student needs at least one subject and marks of at least 40% of the maximum in every subject.

## Technology stack

| Technology | Role |
| --- | --- |
| C++11 | Application logic, data models, and terminal interface |
| C++ standard library | Vectors, sorting, numeric parsing, formatted console output, and file streams |
| GCC or Apple Clang | Build the application from its single source file |
| TXT, PDF, and JSON | Local storage (TXT) and report exports |

## Data storage

`students.dat` is a local runtime file and is excluded from the GitHub repository. A fresh clone starts with an empty roster. When you choose **0 · Save & Exit**, the app creates the file in the directory where you launched it, provided that directory is writable. On later runs, the app validates every record at startup. An incomplete, malformed, duplicate, or unreadable file causes startup to stop without modifying it. On save, the previous file is copied to `students.dat.bak` and the new roster is written to a temporary file before replacing the original. An unsuccessful save reports an error and preserves the original. There is no database server, connection string, SQL schema, or separate configuration step.

| Record part | Stored values | Layout |
| --- | --- | --- |
| Student details | Roll number (integer), name (text), age (integer), course (text) | Four lines in that order |
| Subject count | Number of subjects (integer) | One line |
| Each subject | Name (text), earned marks and maximum marks (numbers) | Subject name on one line, then earned and maximum marks separated by a space on the next |

Student records follow one another in the same file. Each student record contains its own subjects, and the add operation enforces unique roll numbers in memory. Add, update, and delete take effect immediately in the running session and persist when the whole roster is written at exit. Report exports are separate files and are written as soon as you choose to export.

To inspect or back up records, choose **0 · Save & Exit**, then open or copy `students.dat`. To start with an empty roster while keeping the old data, move the file to a separate backup location while the app is closed and launch again. Use fictional records in shared examples. The data file and generated reports can contain names, ages, and marks.

## Project structure

```text
.
├── StudentReportCard.cpp  # Entry point, models, menu, grading, and storage
├── ReportEncoding.h      # Unicode decoding and JSON escaping
├── ReportPdf.h           # Standalone paginated PDF writer
├── tests/
│   └── test_regressions.py # Command-line regression checks (Python 3)
├── README.md              # Setup and usage guide
├── LICENSE                # MIT license text
└── .gitignore             # Local records, reports, and Windows executables
```

The tree shows the files intended for GitHub. The app generates `students.dat` and TXT, PDF, or JSON report exports locally. Git ignores them and their temporary files.

## Setup

Use Git to clone and a compiler with C++11 support. The app has no third-party runtime dependencies. Replace `<repository-url>` with the clone URL of the new GitHub repository.

```sh
git clone "<repository-url>" student-report-card-generator
cd student-report-card-generator
```

Run the build and launch commands below from the project directory. A successful launch shows the numbered menu in the terminal. Choose **0 · Save & Exit** when finished. The app writes its data and exports to the directory from which you launch it. Numeric inputs allow surrounding whitespace, reject malformed or non-finite values, and prompt again when recoverable. Closed input cancels any incomplete menu action and attempts to save completed records; a failed save reports an error.

### Windows (PowerShell)

1. Install [Git for Windows](https://git-scm.com/download/win) and [MSYS2](https://www.msys2.org/).
2. In the **MSYS2 UCRT64** terminal, install GCC.

   ```bash
   pacman -S mingw-w64-ucrt-x86_64-gcc
   ```

3. In PowerShell, from the project directory, add UCRT64 to this session's PATH, compile, and launch. Adjust the path if you installed MSYS2 elsewhere.

   ```powershell
   $env:Path = "C:\msys64\ucrt64\bin;$env:Path"
   g++ -std=c++11 StudentReportCard.cpp -o StudentReportCard.exe
   .\StudentReportCard.exe
   ```

### macOS (Terminal)

1. Install the [Apple Command Line Tools](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools/) and complete the installer prompt. They provide Apple Clang and Git.

   ```sh
   xcode-select --install
   ```

2. Clone the project, then run these commands from its directory.

   ```sh
   c++ -std=c++11 StudentReportCard.cpp -o StudentReportCard
   ./StudentReportCard
   ```

### Linux / Ubuntu (Terminal)

1. On Ubuntu, refresh the package list and install the compiler and Git. On another Linux distribution, install the equivalent packages with its package manager.

   ```bash
   sudo apt update
   sudo apt install build-essential git
   ```

2. Clone the project, then compile and launch from its directory.

   ```bash
   c++ -std=c++11 StudentReportCard.cpp -o StudentReportCard
   ./StudentReportCard
   ```

## Application output and screenshots

### Export a report card

1. For a sample report, choose **1 · Add new student**. Use an unused roll number such as `247`. Enter `Maya Demo`, age `20`, and course `Computer Science`. Add one subject, `Programming`, with maximum marks `100` and marks earned `92`. For an existing student, start at step 2.
2. Choose **3 · Generate report card** and enter the student's roll number. The report appears in the terminal.
3. Select an export format from the numbered menu below. The selected reports are saved in the directory where the app was launched.
4. Choose **0 · Save & Exit** from the main menu to keep the student record for future sessions.

| Export choice | Output for roll number 247 | Use |
| --- | --- | --- |
| 1 · Text | `ReportCard_247.txt` | Readable plain-text report |
| 2 · PDF | `ReportCard_247.pdf` | Formatted printable report |
| 3 · JSON | `ReportCard_247.json` | Structured data for other apps |
| 4 · All formats | All three files | Save every format at once |
| 0 · Cancel | No export | Return to the main menu |

The earlier shortcuts `y`, `p`, `j`, and `n` still work. Existing exports are replaced only after a successful write. If one format fails when exporting all formats, the program reports the failure and attempts the remaining formats.

Report excerpt from the sample above:

```text
 Total      : 92.0 / 100.0
 Percentage : 92.00 %
 Grade      : A+
 Result     : PASS
```

PDF exports produce an A4 report with a subject table, totals, grading, and page numbers. Long names wrap and multiple pages are supported. PDF generation uses standard built-in fonts and needs no external libraries. Printable ASCII and Latin-1 characters are shown directly; other Unicode characters appear as code-point labels, while JSON preserves the complete Unicode text.

JSON exports contain student details, a subjects array with numeric marks and percentages, totals, grade, and result. Strings are escaped so the file can be read by JSON parsers.

Screenshot placeholders for future captures using fictional data:

| Suggested filename | What to capture |
| --- | --- |
| `docs/screenshots/main-menu.png` | The startup menu with all numbered actions visible |
| `docs/screenshots/report-card.png` | A generated report showing the subject breakdown and result |
| `docs/screenshots/rank-list.png` | At least two fictional students ranked by percentage |

## Testing and verification

The regression suite uses Python 3 and a C++11 compiler (GCC by default; set the CXX environment variable to use another compiler). Run it from the repository root with `python tests/test_regressions.py`. The tests compile the application and use temporary directories and fictional records, including JSON parsing, PDF structure and pagination, format selection, cancellation, and partial export failures. For a manual check, run the [sample walkthrough](#export-a-report-card) in an empty working directory using a fresh build. Choose **4 · All formats** and verify the three files contain the same grade and percentage (`92.00 %` in the text report), then restart from that same directory and confirm the roster contains the sample record. To check other paths, use **5** to find `Maya`, **4** to update `Programming`, **6** to view the ranking, and **7** to remove the test record.

There is no GitHub Actions workflow or hosted deployment. The application is built and run locally.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| `g++` or `c++` is unavailable | Install the compiler for your platform. On Windows, check that the MSYS2 UCRT64 `bin` folder is on PATH in the current PowerShell session. |
| The compiler cannot find `StudentReportCard.cpp` | Run the build command from the project directory. |
| Records are missing after restart | Launch from the same working directory and check for `students.dat`. Exit through option **0** and make sure the directory is writable. |
| Subject update says the subject was not found | Enter the exact subject name, including capitalization. |
| A report export does not appear | Choose an export format when prompted and look in the launch directory. Check that you can write there. A successful export for the same roll number replaces its previous report. |
| A data file stops loading partway through | Startup stops without changing the data file. Check the record layout against [Data storage](#data-storage) and recover a valid copy from the backup if needed. |

## Limitations and possible improvements

Records are stored locally in plain text. The app has no accounts, shared access, or graphics. Possible additions include a graphical interface and broader automated checks for grading and storage.

## License

The [MIT License](LICENSE) permits use, modification, and redistribution subject to preserving the copyright and permission notices.
