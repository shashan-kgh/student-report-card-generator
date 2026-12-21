/*
 * ============================================================
 *  STUDENT REPORT CARD GENERATOR  (C++ OOP Project)
 * ============================================================
 *  OOP concepts used:
 *   1. Classes & Objects ........ Subject, Student, ReportCard, StudentManager
 *   2. Encapsulation ............ private/protected data + getters/setters
 *   3. Abstraction .............. abstract class Person (pure virtual function)
 *   4. Inheritance .............. Student : public Person 
 *   5. Polymorphism ............. virtual display(), virtual destructor
 *   6. Operator overloading ..... operator<< , operator> on Student
 *   7. Friend function .......... operator<<
 *   8. Static members ........... Student::totalStudents
 *   9. Exception handling ....... try / catch / throw
 *  10. File handling ............ students.dat (save/load), report txt export
 *  11. STL ...................... vector, sort, algorithm
 *
 *  Compile:  g++ StudentReportCard.cpp -o report -std=c++11
 *  Run:      ./report   (Windows: report.exe)
 * ============================================================
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <iomanip>
#include <algorithm>
#include <stdexcept>
#include <limits>
#include <sstream>
#include <cmath>
#include <locale>
#include "ReportEncoding.h"
#include "ReportPdf.h"
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

using namespace std;

// ------------------------------------------------------------
//  Helper functions for safe input
// ------------------------------------------------------------
string trim(const string &value) {
    const string whitespace = " \t\r\n\f\v";
    size_t first = value.find_first_not_of(whitespace);
    if (first == string::npos) return "";
    return value.substr(first, value.find_last_not_of(whitespace) - first + 1);
}

bool validAge(int age) { return age >= 1 && age <= 150; }

// Propagate closed input to main, outside any partially completed menu action.
class InputClosed : public exception {};

string readLine(const string &prompt) {
    string s;
    cout << prompt;
    if (!getline(cin, s)) throw InputClosed();
    return trim(s);
}

int readInt(const string &prompt) {
    while (true) {
        string s = readLine(prompt);
        try {
            size_t pos;
            int v = stoi(s, &pos);
            if (pos != s.size()) throw invalid_argument("extra chars");
            return v;
        } catch (const invalid_argument &) {
            cout << "  [!] Please enter a valid whole number.\n";
        } catch (const out_of_range &) {
            cout << "  [!] Whole number is out of range.\n";
        }
    }
}

float readFloat(const string &prompt) {
    while (true) {
        string s = readLine(prompt);
        try {
            size_t pos;
            float v = stof(s, &pos);
            if (pos != s.size() || !isfinite(v))
                throw invalid_argument("invalid number");
            return v;
        } catch (const invalid_argument &) {
            cout << "  [!] Please enter a valid finite number.\n";
        } catch (const out_of_range &) {
            cout << "  [!] Number is out of range.\n";
        }
    }
}

// Prompt again until a required field is valid.
string readRequired(const string &prompt) {
    while (true) {
        string value = trim(readLine(prompt));
        if (!value.empty()) return value;
        cout << "  [!] This field cannot be empty.\n";
    }
}

int readPositiveInt(const string &prompt) {
    while (true) {
        int value = readInt(prompt);
        if (value > 0) return value;
        cout << "  [!] Please enter a number greater than zero.\n";
    }
}

// ------------------------------------------------------------
//  Checked file operations (the file format is unchanged)
// ------------------------------------------------------------
enum class FileState { missing, regular, inaccessible };

FileState fileState(const string &path) {
#ifdef _WIN32
    DWORD attributes = GetFileAttributesA(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
                   ? FileState::missing : FileState::inaccessible;
    }
    return (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT |
                          FILE_ATTRIBUTE_DEVICE))
               ? FileState::inaccessible : FileState::regular;
#else
    struct stat info;
    if (lstat(path.c_str(), &info) != 0)
        return errno == ENOENT ? FileState::missing : FileState::inaccessible;
    return S_ISREG(info.st_mode) ? FileState::regular : FileState::inaccessible;
#endif
}

// Use an exclusive temporary file so an abandoned temporary is never overwritten.
bool reserveTemporary(const string &path) {
#ifdef _WIN32
    int fd = _open(path.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL,
                   _S_IREAD | _S_IWRITE);
    if (fd < 0) return false;
    if (_close(fd) == 0) return true;
#else
    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return false;
    if (close(fd) == 0) return true;
#endif
    remove(path.c_str());
    return false;
}

bool replaceFile(const string &temp, const string &target) {
#ifdef _WIN32
    return MoveFileExA(temp.c_str(), target.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(temp.c_str(), target.c_str()) == 0;
#endif
}

template <typename Writer>
bool writeSafely(const string &target, Writer writer) {
    if (fileState(target) == FileState::inaccessible) {
        cerr << "  [!] Cannot replace " << target << ".\n";
        return false;
    }
    const string temp = target + ".tmp";
    if (!reserveTemporary(temp)) {
        cerr << "  [!] Cannot create temporary file " << temp << ".\n";
        return false;
    }

    ofstream out(temp, ios::binary | ios::trunc);
    bool written = out && writer(out);
    out.flush();
    out.close();
    if (written && out && replaceFile(temp, target)) return true;

    remove(temp.c_str());
    cerr << "  [!] Could not write or replace " << target << ".\n";
    return false;
}

bool copyFileContents(const string &source, ostream &out) {
    ifstream in(source, ios::binary);
    if (!in) return false;
    char buffer[4096];
    while (in.read(buffer, sizeof(buffer)) || in.gcount() > 0) {
        out.write(buffer, in.gcount());
        if (!out) return false;
    }
    return in.eof() && !in.bad();
}

bool readRecordLine(istream &in, string &line) {
    if (!getline(in, line)) return false;
    // Accept both LF and CRLF files on any supported platform.
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

string requiredRecordLine(istream &in) {
    string line;
    if (!readRecordLine(in, line)) throw runtime_error("Incomplete record.");
    return line;
}

int parseRecordInt(const string &line) {
    istringstream input(line);
    int value;
    if (!(input >> value)) throw runtime_error("Invalid integer in record.");
    input >> ws;
    if (!input.eof()) throw runtime_error("Unexpected text in record.");
    return value;
}

// ------------------------------------------------------------
//  Class: Subject  (name + marks obtained + maximum marks)
// ------------------------------------------------------------
class Subject {
private:
    string name;
    float marks;
    float maxMarks;

public:
    Subject() : name(""), marks(0), maxMarks(100) {}

    Subject(const string &n, float m, float mx = 100) : name(n), maxMarks(mx) {
        if (trim(n).empty()) throw invalid_argument("Subject name cannot be empty.");
        if (!isfinite(mx) || mx <= 0)
            throw out_of_range("Maximum marks must be finite and greater than zero.");
        setMarks(m);
    }

    // Setter with validation -> throws exception on bad data
    void setMarks(float m) {
        if (!isfinite(m) || m < 0 || m > maxMarks) {
            ostringstream message;
            message << "Marks must be finite and between 0 and " << maxMarks << ".";
            throw out_of_range(message.str());
        }
        marks = m;
    }

    string getName() const { return name; }
    float getMarks() const { return marks; }
    float getMaxMarks() const { return maxMarks; }
};

// ------------------------------------------------------------
//  Abstract base class: Person
// ------------------------------------------------------------
class Person {
protected:
    string name;
    int age;

public:
    Person(const string &n = "", int a = 0) : name(n), age(a) {}
    virtual ~Person() {}  // virtual destructor

    string getName() const { return name; }
    int getAge() const { return age; }
    void setName(const string &n) { name = n; }
    void setAge(int a) { age = a; }

    // Pure virtual function -> makes Person an abstract class
    virtual void display() const = 0;
};

// ------------------------------------------------------------
//  Derived class: Student
// ------------------------------------------------------------
class Student : public Person {
private:
    int rollNo;
    string course;
    vector<Subject> subjects;

public:
    static int totalStudents;  // Counts live Student objects, including copies.

    Student() : Person(), rollNo(0), course("") { totalStudents++; }

    Student(int roll, const string &n, int a, const string &c)
        : Person(n, a), rollNo(roll), course(c) {
        if (roll <= 0) throw invalid_argument("Roll number must be greater than zero.");
        if (!validAge(a)) throw invalid_argument("Age must be between 1 and 150.");
        if (trim(n).empty() || trim(c).empty())
            throw invalid_argument("Name and course cannot be empty.");
        totalStudents++;
    }

    // Copies are separate live objects and must also be counted.
    Student(const Student &other)
        : Person(other), rollNo(other.rollNo), course(other.course),
          subjects(other.subjects) {
        totalStudents++;
    }

    ~Student() { totalStudents--; }

    // Assignment replaces an existing object, so the live-object count is unchanged.
    Student &operator=(const Student &other) {
        if (this != &other) {
            Person::operator=(other);
            rollNo = other.rollNo;
            course = other.course;
            subjects = other.subjects;
        }
        return *this;
    }

    // ----- getters -----
    int getRollNo() const { return rollNo; }
    string getCourse() const { return course; }
    const vector<Subject> &getSubjects() const { return subjects; }

    // ----- subject handling -----
    bool hasSubject(const string &subName) const {
        for (const auto &subject : subjects)
            if (trim(subject.getName()) == trim(subName)) return true;
        return false;
    }

    void addSubject(const Subject &s) {
        if (hasSubject(s.getName()))
            throw invalid_argument("A subject with this name already exists.");
        subjects.push_back(s);
    }

    bool updateMarks(const string &subName, float newMarks) {
        for (auto &s : subjects) {
            if (trim(s.getName()) == trim(subName)) {
                s.setMarks(newMarks);  // may throw
                return true;
            }
        }
        return false;
    }

    // ----- calculations -----
    double getTotal() const {
        double t = 0;
        for (const auto &s : subjects) t += s.getMarks();
        return t;
    }

    double getMaxTotal() const {
        double t = 0;
        for (const auto &s : subjects) t += s.getMaxMarks();
        return t;
    }

    // Weight each subject by its maximum marks when calculating the overall percentage.
    float getPercentage() const {
        double mx = getMaxTotal();
        return mx == 0 ? 0 : (getTotal() / mx) * 100.0f;
    }

    // Grades use the same percentage thresholds for subjects and the overall result.
    static string gradeFor(float percent) {
        if (percent >= 90) return "A+";
        if (percent >= 80) return "A";
        if (percent >= 70) return "B";
        if (percent >= 60) return "C";
        if (percent >= 50) return "D";
        return "F";
    }

    string getGrade() const { return gradeFor(getPercentage()); }

    bool hasPassed() const {
        if (subjects.empty()) return false;
        for (const auto &s : subjects)  // need 40% in every subject
            if (s.getMarks() < 0.4f * s.getMaxMarks()) return false;
        return true;
    }

    // ----- operator overloading: compare students by percentage -----
    bool operator>(const Student &o) const {
        return getPercentage() > o.getPercentage();
    }

    // ----- polymorphism: overrides Person::display() -----
    void display() const override {
        cout << left << setw(8) << rollNo << setw(22) << name << setw(6) << age
             << setw(12) << course << setw(10) << fixed << setprecision(2)
             << getPercentage() << getGrade() << "\n";
    }

    // ----- friend function: stream output -----
    friend ostream &operator<<(ostream &os, const Student &s);

    // ----- file handling -----
    // Store each student as lines of text: details, subject count, then subject data.
    bool save(ostream &out) const {
        out << rollNo << '\n' << name << '\n' << age << '\n' << course << '\n'
            << subjects.size() << '\n';
        out << setprecision(numeric_limits<float>::max_digits10);
        for (const auto &s : subjects)
            out << s.getName() << '\n' << s.getMarks() << ' ' << s.getMaxMarks()
                << '\n';
        return static_cast<bool>(out);
    }

    // Return false only at a clean end of file. Invalid records throw instead.
    bool load(istream &in) {
        string line;
        if (!readRecordLine(in, line)) {
            if (in.eof() && !in.bad()) return false;
            throw runtime_error("Could not read record.");
        }
        int roll = parseRecordInt(line);
        string studentName = requiredRecordLine(in);
        int studentAge = parseRecordInt(requiredRecordLine(in));
        string studentCourse = requiredRecordLine(in);
        int n = parseRecordInt(requiredRecordLine(in));
        if (n <= 0) throw runtime_error("Subject count must be positive.");

        Student loaded(roll, studentName, studentAge, studentCourse);
        for (int i = 0; i < n; i++) {
            string sn = requiredRecordLine(in);
            istringstream input(requiredRecordLine(in));
            float m, mx;
            if (!(input >> m >> mx))
                throw runtime_error("Invalid subject marks.");
            input >> ws;
            if (!input.eof()) throw runtime_error("Unexpected text after subject marks.");
            loaded.addSubject(Subject(sn, m, mx));
        }
        *this = loaded;
        return true;
    }
};

int Student::totalStudents = 0;  // static member definition

ostream &operator<<(ostream &os, const Student &s) {
    os << "Roll No: " << s.rollNo << ", Name: " << s.name
       << ", Course: " << s.course << ", " << fixed << setprecision(2)
       << s.getPercentage() << "% (" << s.getGrade() << ")";
    return os;
}

// ------------------------------------------------------------
//  Class: ReportCard  (responsible only for presenting a report)
// ------------------------------------------------------------
class ReportCard {
public:
    static void print(const Student &s, ostream &os = cout) {
        os << "\n==============================================================\n";
        os << "                 UNIVERSITY STUDENT REPORT CARD\n";
        os << "==============================================================\n";
        os << " Name    : " << s.getName() << "\n";
        os << " Roll No : " << s.getRollNo() << "\n";
        os << " Age     : " << s.getAge() << "\n";
        os << " Course  : " << s.getCourse() << "\n";
        os << "--------------------------------------------------------------\n";
        os << left << setw(5) << " No" << setw(25) << "Subject" << setw(12)
           << "Marks" << setw(10) << "Max" << setw(10) << "Percent" << "Grade\n";
        os << "--------------------------------------------------------------\n";

        int i = 1;
        for (const auto &sub : s.getSubjects()) {
            float p = sub.getMaxMarks() == 0
                          ? 0
                          : sub.getMarks() / sub.getMaxMarks() * 100.0f;
            os << " " << left << setw(4) << i++ << setw(25) << sub.getName()
               << setw(12) << fixed << setprecision(1) << sub.getMarks()
               << setw(10) << setprecision(0) << sub.getMaxMarks() << setw(10)
               << setprecision(1) << p << Student::gradeFor(p) << "\n";
        }

        os << "--------------------------------------------------------------\n";
        os << " Total      : " << fixed << setprecision(1) << s.getTotal()
           << " / " << s.getMaxTotal() << "\n";
        os << " Percentage : " << setprecision(2) << s.getPercentage() << " %\n";
        os << " Grade      : " << s.getGrade() << "\n";
        os << " Result     : " << (s.hasPassed() ? "PASS" : "FAIL") << "\n";
        os << "==============================================================\n";
    }

    // Exporting the same roll number again replaces its previous report.
    static bool exportToFile(const Student &s) {
        string fname = "ReportCard_" + to_string(s.getRollNo()) + ".txt";
        if (!writeSafely(fname, [&s](ostream &out) {
                print(s, out);
                return static_cast<bool>(out);
            })) return false;
        cout << "Report saved to file: " << fname << "\n";
        return true;
    }

    static bool exportToJSON(const Student &s) {
        string fname = "ReportCard_" + to_string(s.getRollNo()) + ".json";
        if (!writeSafely(fname, [&s](ostream &out) {
                using ReportEncoding::jsonString;
                out.imbue(locale::classic());
                out << setprecision(numeric_limits<float>::max_digits10)
                    << "{\n  \"rollNo\": " << s.getRollNo()
                    << ",\n  \"name\": " << jsonString(s.getName())
                    << ",\n  \"age\": " << s.getAge()
                    << ",\n  \"course\": " << jsonString(s.getCourse())
                    << ",\n  \"subjects\": [\n";
                bool first = true;
                for (const auto &sub : s.getSubjects()) {
                    if (!first) out << ",\n";
                    first = false;
                    float percent = sub.getMarks() / sub.getMaxMarks() * 100.0f;
                    out << "    {\"name\": " << jsonString(sub.getName())
                        << ", \"marks\": " << sub.getMarks()
                        << ", \"maxMarks\": " << sub.getMaxMarks()
                        << ", \"percentage\": " << percent
                        << ", \"grade\": " << jsonString(Student::gradeFor(percent))
                        << "}";
                }
                out << "\n  ],\n  \"totalMarks\": "
                    << setprecision(numeric_limits<double>::max_digits10) << s.getTotal()
                    << ",\n  \"maxTotalMarks\": " << s.getMaxTotal()
                    << setprecision(numeric_limits<float>::max_digits10)
                    << ",\n  \"percentage\": " << s.getPercentage()
                    << ",\n  \"grade\": " << jsonString(s.getGrade())
                    << ",\n  \"result\": " << jsonString(s.hasPassed() ? "PASS" : "FAIL")
                    << "\n}\n";
                return static_cast<bool>(out);
            })) return false;
        cout << "Report saved to file: " << fname << "\n";
        return true;
    }

    static bool exportToPDF(const Student &s) {
        string fname = "ReportCard_" + to_string(s.getRollNo()) + ".pdf";
        if (!writeSafely(fname, [&s](ostream &out) {
                ReportPdf::Document pdf(s.getRollNo());
                pdf.addText("Name: " + s.getName());
                pdf.addText("Age: " + to_string(s.getAge()));
                pdf.addText("Course: " + s.getCourse());
                pdf.addText("");
                pdf.beginSubjects();
                size_t index = 1;
                for (const auto &sub : s.getSubjects()) {
                    float percent = sub.getMarks() / sub.getMaxMarks() * 100.0f;
                    pdf.addSubject(index++, sub.getName(), sub.getMarks(),
                                   sub.getMaxMarks(), percent, Student::gradeFor(percent));
                }
                pdf.endSubjects();
                pdf.addText("Total: " + ReportPdf::number(s.getTotal()) + " / " +
                            ReportPdf::number(s.getMaxTotal()));
                pdf.addText("Percentage: " + ReportPdf::number(s.getPercentage(), true) + " %");
                pdf.addText("Grade: " + s.getGrade());
                pdf.addText(string("Result: ") + (s.hasPassed() ? "PASS" : "FAIL"));
                return pdf.write(out);
            })) return false;
        cout << "Report saved to file: " << fname << "\n";
        return true;
    }
};

// ------------------------------------------------------------
//  Class: StudentManager  (handles the collection + file storage)
// ------------------------------------------------------------
class StudentManager {
private:
    vector<Student> students;
    const string dataFile = "students.dat";

    Student *find(int roll) {
        for (auto &s : students)
            if (s.getRollNo() == roll) return &s;
        return nullptr;
    }

public:
    bool loadFromFile() {
        FileState state = fileState(dataFile);
        if (state == FileState::missing) return true;  // first run
        if (state != FileState::regular) {
            cerr << "  [!] Cannot open " << dataFile << ". Data was not changed.\n";
            return false;
        }
        ifstream in(dataFile, ios::binary);
        if (!in) {
            cerr << "  [!] Cannot open " << dataFile << ". Data was not changed.\n";
            return false;
        }

        // Only publish the new roster when every record has been validated.
        vector<Student> loaded;
        try {
            Student s;
            while (s.load(in)) {
                for (const auto &record : loaded)
                    if (record.getRollNo() == s.getRollNo())
                        throw runtime_error("Duplicate roll number.");
                loaded.push_back(s);
            }
        } catch (const exception &e) {
            cerr << "  [!] Cannot load " << dataFile << ", record "
                 << loaded.size() + 1 << ": " << e.what()
                 << " Data was not changed.\n";
            return false;
        }
        students.swap(loaded);
        return true;
    }

    bool saveToFile() const {
        FileState state = fileState(dataFile);
        if (state == FileState::inaccessible) {
            cerr << "  [!] Cannot access " << dataFile << ". Data was not changed.\n";
            return false;
        }
        // Preserve the previous file before replacing it with the current roster.
        if (state == FileState::regular &&
            !writeSafely(dataFile + ".bak", [this](ostream &out) {
                return copyFileContents(dataFile, out);
            })) {
            cerr << "  [!] Backup failed. Data was not changed.\n";
            return false;
        }
        return writeSafely(dataFile, [this](ostream &out) {
            for (const auto &s : students)
                if (!s.save(out)) return false;
            return true;
        });
    }

    void addStudent() {
        int roll = readPositiveInt("Roll number: ");
        if (find(roll)) {
            cout << "  [!] A student with this roll number already exists.\n";
            return;
        }
        string name = readRequired("Name: ");
        int age;
        while (true) {
            age = readInt("Age: ");
            if (validAge(age)) break;
            cout << "  [!] Age must be between 1 and 150.\n";
        }
        string course = readRequired("Course (e.g. BTech-CSE): ");

        Student s(roll, name, age, course);

        int n = readPositiveInt("Number of subjects: ");
        for (int i = 0; i < n; i++) {
            string sub;
            while (true) {
                sub = readRequired("  Subject " + to_string(i + 1) + " name: ");
                if (!s.hasSubject(sub)) break;
                cout << "  [!] A subject with this name already exists.\n";
            }
            float mx;
            while (true) {
                mx = readFloat("  Maximum marks: ");
                if (isfinite(mx) && mx > 0) break;
                cout << "  [!] Maximum marks must be finite and greater than zero.\n";
            }
            while (true) {
                float m = readFloat("  Marks obtained: ");
                try {
                    s.addSubject(Subject(sub, m, mx));
                    break;
                } catch (const out_of_range &e) {
                    cout << "  [!] " << e.what() << "\n";
                }
            }
        }
        students.push_back(s);
        cout << "Student added successfully!\n";
    }

    void showAll() const {
        if (students.empty()) {
            cout << "No records found.\n";
            return;
        }
        cout << "\n" << left << setw(8) << "Roll" << setw(22) << "Name"
             << setw(6) << "Age" << setw(12) << "Course" << setw(10) << "Percent"
             << "Grade\n";
        cout << string(64, '-') << "\n";
        for (const auto &s : students) s.display();  // calls Student::display()
        cout << "\nTotal students: " << Student::totalStudents << "\n";
    }

    void generateReport() {
        int roll = readPositiveInt("Enter roll number: ");
        Student *s = find(roll);
        if (!s) {
            cout << "  [!] Student not found.\n";
            return;
        }
        ReportCard::print(*s);
        cout << "\nSelect export format:\n"
             << " 1. Text (.txt)\n"
             << " 2. PDF  (.pdf)\n"
             << " 3. JSON (.json)\n"
             << " 4. All formats\n"
             << " 0. Cancel\n";
        while (true) {
            string ans = readLine("Enter export choice: ");
            if (ans == "0" || ans == "n" || ans == "N") return;
            // Retain the previous export shortcuts for existing users.
            if (ans == "1" || ans == "y" || ans == "Y") {
                ReportCard::exportToFile(*s);
                return;
            }
            if (ans == "2" || ans == "p" || ans == "P") {
                ReportCard::exportToPDF(*s);
                return;
            }
            if (ans == "3" || ans == "j" || ans == "J") {
                ReportCard::exportToJSON(*s);
                return;
            }
            if (ans == "4") {
                // Attempt every format, even if another export fails.
                bool textSaved = ReportCard::exportToFile(*s);
                bool pdfSaved = ReportCard::exportToPDF(*s);
                bool jsonSaved = ReportCard::exportToJSON(*s);
                if (textSaved && pdfSaved && jsonSaved)
                    cout << "All report formats saved successfully.\n";
                else
                    cerr << "  [!] One or more report formats could not be saved.\n";
                return;
            }
            cout << "  [!] Invalid export choice. Enter 0-4.\n";
        }
    }

    void updateMarks() {
        int roll = readPositiveInt("Enter roll number: ");
        Student *s = find(roll);
        if (!s) {
            cout << "  [!] Student not found.\n";
            return;
        }
        string sub = readLine("Subject name to update: ");
        while (true) {
            float m = readFloat("New marks: ");
            try {
                if (s->updateMarks(sub, m))
                    cout << "Marks updated.\n";
                else
                    cout << "  [!] Subject not found for this student.\n";
                return;
            } catch (const out_of_range &e) {
                cout << "  [!] " << e.what() << "\n";
            }
        }
    }

    void deleteStudent() {
        int roll = readPositiveInt("Enter roll number to delete: ");
        // Move matching records to the end, then erase them from the vector.
        auto it = remove_if(students.begin(), students.end(),
                            [roll](const Student &s) { return s.getRollNo() == roll; });
        if (it == students.end()) {
            cout << "  [!] Student not found.\n";
            return;
        }
        students.erase(it, students.end());
        cout << "Student deleted.\n";
    }

    void searchByName() const {
        string key = readLine("Enter name (or part of it): ");
        transform(key.begin(), key.end(), key.begin(), ::tolower);
        bool found = false;
        for (const auto &s : students) {
            string n = s.getName();
            transform(n.begin(), n.end(), n.begin(), ::tolower);
            if (n.find(key) != string::npos) {
                cout << s << "\n";  // uses overloaded <<
                found = true;
            }
        }
        if (!found) cout << "No matching student.\n";
    }

    void rankList() const {
        if (students.empty()) {
            cout << "No records found.\n";
            return;
        }
        // Sort a copy so ranking does not change the stored order.
        vector<Student> sorted = students;
        // uses the overloaded operator> for sorting (highest first)
        sort(sorted.begin(), sorted.end(),
             [](const Student &a, const Student &b) { return a > b; });

        cout << "\n----------------------- RANK LIST -----------------------\n";
        cout << left << setw(6) << "Rank" << setw(8) << "Roll" << setw(22)
             << "Name" << setw(10) << "Percent" << "Grade\n";
        cout << string(54, '-') << "\n";
        int rank = 1;
        for (const auto &s : sorted) {
            cout << left << setw(6) << rank++ << setw(8) << s.getRollNo()
                 << setw(22) << s.getName() << setw(10) << fixed
                 << setprecision(2) << s.getPercentage() << s.getGrade() << "\n";
        }
    }
};

// ------------------------------------------------------------
//  main(): menu-driven program
// ------------------------------------------------------------
int main() {
    StudentManager manager;
    if (!manager.loadFromFile()) return 1;
    int choice;

    bool inputError = false;
    try {
        do {
            cout << "\n========== STUDENT REPORT CARD GENERATOR ==========\n";
            cout << " 1. Add new student\n";
            cout << " 2. Show all students\n";
            cout << " 3. Generate report card\n";
            cout << " 4. Update marks\n";
            cout << " 5. Search student by name\n";
            cout << " 6. Rank list (topper first)\n";
            cout << " 7. Delete student\n";
            cout << " 0. Save & Exit\n";
            cout << "===================================================\n";
            choice = readInt("Enter your choice: ");

            switch (choice) {
                case 1: manager.addStudent(); break;
                case 2: manager.showAll(); break;
                case 3: manager.generateReport(); break;
                case 4: manager.updateMarks(); break;
                case 5: manager.searchByName(); break;
                case 6: manager.rankList(); break;
                case 7: manager.deleteStudent(); break;
                case 0: break;
                default: cout << "  [!] Invalid choice.\n";
            }
        } while (choice != 0);
    } catch (const InputClosed &) {
        inputError = !cin.eof() || cin.bad();
        cout << "\nInput ended or is unavailable. Saving completed records.\n";
    }

    if (!manager.saveToFile()) {
        cerr << "  [!] Save failed. Goodbye.\n";
        return 1;
    }
    cout << "Data saved. Goodbye!\n";

    return inputError ? 1 : 0;
}
