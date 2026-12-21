"""Regression tests for the command-line application (Python 3, no dependencies)."""
from pathlib import Path
import json
import os
import re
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
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                encoding="utf-8", errors="replace", timeout=5)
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


    def test_corrupt_or_duplicate_data_never_overwritten(self):
        valid = "247\nMaya Demo\n20\nComputing\n1\nMath\n92 100\n"
        for bad in ("bad", "248\nName\n20\nComputing\n1\nMath\n", valid,
                    "248\nName\n20\nComputing\n1\nMath\nnan 100\n",
                    "248\nName\n20\nComputing\n1\nMath\n50 0\n",
                    "248\nName\n20\nComputing\n2\nMath\n40 100\nMath\n30 100\n",
                    "248\nName\n20\nComputing\n1\nMath\n50 100 junk\n"):
            with self.subTest(record=bad):
                original = (valid + bad).encode()
                self.data.write_bytes(original)
                output = self.run_app("0", status=1)
                self.assertIn("Cannot load", output)
                self.assertEqual(self.data.read_bytes(), original)
                self.assertFalse((self.root / "students.dat.bak").exists())

    def test_safe_save_backup_and_precision(self):
        original = b"247\r\nMaya Demo\r\n20\r\nComputing\r\n1\r\nMath\r\n92 100\r\n"
        self.data.write_bytes(original)
        output = self.run_app("4", "247", "Math", "91.234567", "0")
        self.assertIn("Data saved", output)
        self.assertEqual((self.root / "students.dat.bak").read_bytes(), original)
        saved = self.data.read_bytes()
        self.assertIn(b"91.234", saved)
        self.assertIn("91.23", self.run_app("2", "0"))
        self.assertEqual(self.data.read_bytes(), saved)

    def test_failed_save_and_export_preserve_original(self):
        original = b"247\nMaya Demo\n20\nComputing\n1\nMath\n92 100\n"
        self.data.write_bytes(original)
        (self.root / "students.dat.tmp").write_bytes(b"stale temporary")
        output = self.run_app("4", "247", "Math", "90", "0", status=1)
        self.assertNotIn("Data saved", output)
        self.assertEqual(self.data.read_bytes(), original)
        self.assertEqual((self.root / "students.dat.tmp").read_bytes(), b"stale temporary")
        (self.root / "students.dat.tmp").unlink()
        report = self.root / "ReportCard_247.txt"
        report.write_bytes(b"earlier report")
        (self.root / "ReportCard_247.txt.tmp").mkdir()
        output = self.run_app("3", "247", "y", "0")
        self.assertNotIn("Report saved to file", output)
        self.assertIn("Cannot create temporary file", output)
        self.assertEqual(report.read_bytes(), b"earlier report")

    def test_inaccessible_store_and_backup_failure(self):
        self.data.mkdir()
        output = self.run_app("0", status=1)
        self.assertIn("Cannot open", output)
        self.assertTrue(self.data.is_dir())
        self.data.rmdir()
        original = b"247\nMaya Demo\n20\nComputing\n1\nMath\n92 100\n"
        self.data.write_bytes(original)
        (self.root / "students.dat.bak").mkdir()
        output = self.run_app("0", status=1)
        self.assertIn("Backup failed", output)
        self.assertEqual(self.data.read_bytes(), original)


    def test_numeric_input_and_whitespace(self):
        output = self.run_app("", "abc", "9999999999999999", "1x", " 1 ",
                              " 247 ", " Maya Demo ", " 20 ", " Computing ", " 1 ",
                              " Math ", "NaN", "+inf", "-inf", "1e999", "100x", " 100 ",
                              "NaN", "abc", "", "1e999", " 92 ", " 0 ")
        self.assertIn("valid whole number", output)
        self.assertIn("Whole number is out of range", output)
        self.assertIn("valid finite number", output)
        self.assertIn("Number is out of range", output)
        self.assertIn("Student added successfully", output)
        self.assertIn("92 100", self.data.read_text())

    def test_eof_cancels_incomplete_student_and_saves_completed_record(self):
        original = b"247\nMaya Demo\n20\nComputing\n1\nMath\n92 100\n"
        self.data.write_bytes(original)
        for lines in ((), ("1",), ("1", "300", "Partial", "20", "CS", "1", "Math", "100")):
            with self.subTest(lines=lines):
                result = subprocess.run([str(self.binary)], cwd=self.root,
                    input="\n".join(lines), text=True, capture_output=True, timeout=5)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("Input ended", result.stdout)
                self.assertIn("Data saved", result.stdout)
                self.assertEqual(self.data.read_bytes(), original)

    def test_eof_does_not_claim_success_when_save_fails(self):
        original = b"247\nMaya Demo\n20\nComputing\n1\nMath\n92 100\n"
        self.data.write_bytes(original)
        (self.root / "students.dat.tmp").mkdir()
        result = subprocess.run([str(self.binary)], cwd=self.root, input="",
            text=True, capture_output=True, timeout=5)
        self.assertEqual(result.returncode, 1)
        self.assertNotIn("Data saved", result.stdout)
        self.assertIn("Save failed", result.stderr)
        self.assertEqual(self.data.read_bytes(), original)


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



    def test_json_export_preserves_values_and_escapes_text(self):
        name = 'Maya "Demo" \\ café 😀'
        course = "Computer\tScience"
        subject = 'Programming "Basics"'
        self.data.write_bytes(
            f"247\n{name}\n20\n{course}\n1\n{subject}\n92 100\n".encode("utf-8"))
        output = self.run_app("3", "247", "j", "0")
        self.assertIn("Report saved to file: ReportCard_247.json", output)
        report = json.loads((self.root / "ReportCard_247.json").read_text(encoding="utf-8"))
        self.assertEqual(report, {"rollNo": 247, "name": name, "age": 20,
                         "course": course, "subjects": [{"name": subject, "marks": 92,
                         "maxMarks": 100, "percentage": 92, "grade": "A+"}],
                         "totalMarks": 92, "maxTotalMarks": 100, "percentage": 92,
                         "grade": "A+", "result": "PASS"})

    def test_failed_json_export_preserves_previous_report(self):
        self.data.write_text("247\nMaya Demo\n20\nCS\n1\nMath\n92 100\n")
        report = self.root / "ReportCard_247.json"
        report.write_bytes(b"previous report")
        (self.root / "ReportCard_247.json.tmp").mkdir()
        output = self.run_app("3", "247", "j", "0")
        self.assertNotIn("Report saved to file", output)
        self.assertIn("Cannot create temporary file", output)
        self.assertEqual(report.read_bytes(), b"previous report")

    def test_pdf_export_contains_paginated_report_and_valid_offsets(self):
        subjects = ["Programming (Basics) \\ café"] + [
            f"Subject {i} with a deliberately long name" for i in range(1, 65)]
        self.data.write_bytes(("247\nMaya Demo\n20\nComputer Science\n65\n" +
            "".join(f"{name}\n92 100\n" for name in subjects)).encode("utf-8"))
        output = self.run_app("3", "247", "p", "0")
        self.assertIn("Report saved to file: ReportCard_247.pdf", output)
        pdf = (self.root / "ReportCard_247.pdf").read_bytes()
        self.assertTrue(pdf.startswith(b"%PDF-1.4"))
        self.assertTrue(pdf.endswith(b"%%EOF\n"))
        xref = int(re.search(rb"startxref\n(\d+)\n%%EOF", pdf).group(1))
        self.assertEqual(pdf[xref:xref + 4], b"xref")
        entries = pdf[xref:].splitlines()
        count = int(entries[1].split()[1])
        for number, entry in enumerate(entries[3:count + 2], start=1):
            offset = int(entry[:10])
            self.assertTrue(pdf[offset:].startswith(f"{number} 0 obj\n".encode()))
        pages = int(re.search(rb"/Type /Pages /Count (\d+)", pdf).group(1))
        self.assertGreater(pages, 1)
        self.assertEqual(len(re.findall(rb"/Type /Page /Parent", pdf)), pages)
        text = "\n".join(bytes.fromhex(chunk.decode()).decode("cp1252")
                         for chunk in re.findall(rb"<([0-9A-F]*)> Tj", pdf))
        self.assertIn("Maya Demo", text)
        self.assertIn("Programming (Basics) \\ café", text)
        self.assertIn("Subject 64", text)
        self.assertIn("Total: 5980 / 6500", text)
        self.assertIn("Percentage: 92.00 %", text)
        self.assertIn("Grade: A+", text)
        self.assertIn("Result: PASS", text)
        self.assertIn(f"Page {pages} of {pages}", text)

    def test_failed_pdf_export_preserves_previous_report(self):
        self.data.write_text("247\nMaya Demo\n20\nCS\n1\nMath\n92 100\n")
        report = self.root / "ReportCard_247.pdf"
        report.write_bytes(b"previous report")
        (self.root / "ReportCard_247.pdf.tmp").mkdir()
        output = self.run_app("3", "247", "p", "0")
        self.assertNotIn("Report saved to file", output)
        self.assertIn("Cannot create temporary file", output)
        self.assertEqual(report.read_bytes(), b"previous report")

    def test_export_menu_individual_formats_and_cancel(self):
        self.data.write_text("247\nMaya Demo\n20\nCS\n1\nMath\n92 100\n")
        output = self.run_app("3", "247", "invalid", "9", "0", "0")
        self.assertIn("Select export format", output)
        self.assertEqual(output.count("Invalid export choice"), 2)
        self.assertEqual(list(self.root.glob("ReportCard_*")), [])
        for choice, extension in (("1", "txt"), ("2", "pdf"), ("3", "json")):
            with self.subTest(choice=choice):
                output = self.run_app("3", "247", choice, "0")
                target = self.root / f"ReportCard_247.{extension}"
                self.assertIn(f"Report saved to file: {target.name}", output)
                self.assertTrue(target.is_file())
                target.unlink()

    def test_export_all_formats_and_partial_failure(self):
        original = "247\nMaya Demo\n20\nCS\n1\nMath\n92 100\n"
        self.data.write_text(original)
        output = self.run_app("3", "247", "4", "0")
        self.assertIn("All report formats saved successfully", output)
        for extension in ("txt", "pdf", "json"):
            self.assertTrue((self.root / f"ReportCard_247.{extension}").is_file())
        self.assertIn("Percentage : 92.00 %", (self.root / "ReportCard_247.txt").read_text())
        report = json.loads((self.root / "ReportCard_247.json").read_text())
        self.assertEqual((report["percentage"], report["grade"], report["result"]),
                         (92, "A+", "PASS"))
        pdf = (self.root / "ReportCard_247.pdf").read_bytes()
        self.assertIn(b"<50657263656E746167653A2039322E30302025>", pdf)
        previous = (self.root / "ReportCard_247.txt").read_bytes()
        (self.root / "ReportCard_247.txt.tmp").mkdir()
        (self.root / "ReportCard_247.pdf").unlink()
        (self.root / "ReportCard_247.json").unlink()
        output = self.run_app("3", "247", "4", "0")
        self.assertIn("One or more report formats could not be saved", output)
        self.assertNotIn("All report formats saved successfully", output)
        self.assertEqual((self.root / "ReportCard_247.txt").read_bytes(), previous)
        self.assertTrue((self.root / "ReportCard_247.pdf").is_file())
        self.assertTrue((self.root / "ReportCard_247.json").is_file())

    def test_eof_at_export_menu_does_not_create_report(self):
        self.data.write_text("247\nMaya Demo\n20\nCS\n1\nMath\n92 100\n")
        output = self.run_app("3", "247")
        self.assertIn("Input ended", output)
        self.assertEqual(list(self.root.glob("ReportCard_*")), [])
        self.assertIn("Maya Demo", self.data.read_text())


if __name__ == "__main__":
    unittest.main()
