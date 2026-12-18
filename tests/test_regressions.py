"""Regression tests for the command-line application (Python 3, no dependencies)."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


class ReportCardTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.build = tempfile.TemporaryDirectory()
        cls.binary = Path(cls.build.name) / ("report.exe" if os.name == "nt" else "report")
        source = Path(__file__).resolve().parents[1] / "StudentReportCard.cpp"
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++11", "-Wall",
                        "-Wextra", "-pedantic", str(source), "-o", str(cls.binary)],
                       check=True)

    @classmethod
    def tearDownClass(cls):
        cls.build.cleanup()

    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        self.data = self.root / "students.dat"

    def run_app(self, *lines, status=0):
        result = subprocess.run([str(self.binary)], cwd=self.root,
                                input="\n".join(lines) + "\n", text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=5)
        self.assertEqual(result.returncode, status, result.stdout)
        return result.stdout

    def test_validation_and_all_menu_options(self):
        output = self.run_app(
            "1", "0", "-4", "247", "", "  ", "Maya Demo",
            "0", "151", "20", " ", "Computer Science", "0", "-1", "2",
            " ", "Programming", "0", "-1", "nan", "inf", "100",
            "-1", "101", "nan", "92",
            "Programming", " Programming ", "Math", "50", "40",
            "1", "247",
            "1", "300", "Ravi Demo", "21", "Computing", "1", "Math", "100", "70",
            "2", "3", "247", "y", "5", "mAyA", "6",
            "4", "247", "Programming", "-1", "inf", "95", "7", "300", "2", "0")
        for message in ("greater than zero", "Age must be between", "cannot be empty",
                        "Maximum marks must be finite", "Marks must be finite",
                        "A subject with this name already exists",
                        "A student with this roll number already exists",
                        "Maya Demo", "Marks updated", "Student deleted", "Total students: 1"):
            self.assertIn(message, output)
        ranks = output.split("RANK LIST", 1)[1]
        self.assertLess(ranks.index("Maya Demo"), ranks.index("Ravi Demo"))
        report = (self.root / "ReportCard_247.txt").read_text()
        self.assertIn("88.00 %", report)
        self.assertIn("Grade      : A", report)
        self.assertIn("Result     : PASS", report)
        self.assertIn("95 100", self.data.read_text())
        self.assertNotIn("Ravi Demo", self.data.read_text())
        self.assertIn("Maya Demo", self.run_app("2", "0"))


    def test_grading_thresholds_and_pass_rule(self):
        self.run_app("1", "301", "Demo One", "20", "CS", "2",
                     "Math", "100", "30", "Programming", "300", "270",
                     "1", "302", "Demo Two", "20", "CS", "1", "Math", "100", "40",
                     "1", "303", "Demo Three", "20", "CS", "1", "Math", "100", "90",
                     "3", "301", "y", "3", "302", "y", "3", "303", "y", "0")
        for roll, percent, grade, result in ((301, "75.00", "B", "FAIL"),
                                             (302, "40.00", "F", "PASS"),
                                             (303, "90.00", "A+", "PASS")):
            with self.subTest(roll=roll):
                report = (self.root / f"ReportCard_{roll}.txt").read_text()
                self.assertIn(f"Percentage : {percent} %", report)
                self.assertIn(f"Grade      : {grade}\n", report)
                self.assertIn(f"Result     : {result}", report)



if __name__ == "__main__":
    unittest.main()
