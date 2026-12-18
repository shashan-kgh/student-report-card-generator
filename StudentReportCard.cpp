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

string readLine(const string &prompt) {
    string s;
    cout << prompt;
    getline(cin, s);
    return s;
}

int readInt(const string &prompt) {
    while (true) {
        cout << prompt;
        string s;
        getline(cin, s);
        try {
            size_t pos;
            int v = stoi(s, &pos);
            if (pos != s.size()) throw invalid_argument("extra chars");
            return v;
        } catch (...) {
            cout << "  [!] Please enter a valid whole number.\n";
        }
    }
}

float readFloat(const string &prompt) {
    while (true) {
        cout << prompt;
        string s;
        getline(cin, s);
        try {
            size_t pos;
            float v = stof(s, &pos);
            if (pos != s.size()) throw invalid_argument("extra chars");
            return v;
        } catch (...) {
            cout << "  [!] Please enter a valid number.\n";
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
    void save(ostream &out) const {
        out << rollNo << '\n' << name << '\n' << age << '\n' << course << '\n'
            << subjects.size() << '\n';
        for (const auto &s : subjects)
            out << s.getName() << '\n' << s.getMarks() << ' ' << s.getMaxMarks()
                << '\n';
    }

    // Read one record in the same order as save(); false ends the loading loop.
    bool load(istream &in) {
        string line;
        try {
            if (!getline(in, line)) return false;
            rollNo = stoi(line);
            getline(in, name);
            getline(in, line);
            age = stoi(line);
            getline(in, course);
            getline(in, line);
            int n = stoi(line);
            subjects.clear();
            for (int i = 0; i < n; i++) {
                string sn;
                float m, mx;
                getline(in, sn);
                getline(in, line);
                istringstream ss(line);
                ss >> m >> mx;
                subjects.push_back(Subject(sn, m, mx));
            }
            return true;
        } catch (...) {
            return false;
        }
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
        ofstream out(fname);
        if (!out) return false;
        print(s, out);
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
    // Load at startup and save the current collection when the manager is destroyed.
    StudentManager() { loadFromFile(); }
    ~StudentManager() { saveToFile(); }

    void loadFromFile() {
        ifstream in(dataFile);
        if (!in) return;  // first run: no file yet
        Student s;
        while (s.load(in)) students.push_back(s);
    }

    void saveToFile() const {
        // Rewrite the data file with the current collection.
        ofstream out(dataFile);
        for (const auto &s : students) s.save(out);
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
        string ans = readLine("Export this report to a text file? (y/n): ");
        if (ans == "y" || ans == "Y") ReportCard::exportToFile(*s);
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
    int choice;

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
            case 0: cout << "Data saved. Goodbye!\n"; break;
            default: cout << "  [!] Invalid choice.\n";
        }
    } while (choice != 0);

    return 0;
}
