#ifndef REPORT_PDF_H
#define REPORT_PDF_H

#include "ReportEncoding.h"
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace ReportPdf {

// The built-in PDF fonts support WinAnsi. Show other Unicode characters
// explicitly as code points rather than silently dropping them.
inline std::string printableText(const std::string &input) {
    std::ostringstream out;
    for (std::size_t pos = 0; pos < input.size();) {
        std::uint32_t value = ReportEncoding::nextCodePoint(input, pos);
        if ((value >= 32 && value <= 126) || (value >= 160 && value <= 255))
            out << static_cast<char>(value);
        else if (value == '\t') out << ' ';
        else out << "[U+" << std::uppercase << std::hex << value << std::dec << ']';
    }
    return out.str();
}

inline std::string number(double value, bool percentage = false) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    if (percentage) out << std::fixed << std::setprecision(2);
    else out << std::setprecision(9);
    out << value;
    return out.str();
}

// Prefer word boundaries; split a single long word only when necessary.
inline std::vector<std::string> wrap(const std::string &text, std::size_t width) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (text.size() - start > width) {
        std::size_t end = text.rfind(' ', start + width);
        if (end == std::string::npos || end <= start) end = start + width;
        lines.push_back(text.substr(start, end - start));
        start = end;
        while (start < text.size() && text[start] == ' ') ++start;
    }
    lines.push_back(text.substr(start));
    return lines;
}

// PDF text is written as hex bytes so parentheses and backslashes are safe.
inline std::string textCommand(const std::string &text, int x, int y,
                               bool heading = false) {
    const char hex[] = "0123456789ABCDEF";
    std::string encoded;
    for (unsigned char byte : text) {
        encoded += hex[byte >> 4];
        encoded += hex[byte & 15];
    }
    std::ostringstream out;
    out << (heading ? "0.12 0.22 0.36 rg\n" : "0.12 0.12 0.12 rg\n")
        << "BT /" << (heading ? "F2 18" : "F1 10") << " Tf "
        << x << ' ' << y << " Td <" << encoded << "> Tj ET\n";
    return out.str();
}

class Document {
private:
    std::vector<std::string> pages;
    int rollNo;
    int y;
    bool inTable;
    static const int columns = 84;
    static const int subjectWidth = 29;

    static std::string row(const std::string &no, const std::string &subject,
                           const std::string &marks, const std::string &maximum,
                           const std::string &percent, const std::string &grade) {
        std::ostringstream out;
        out << std::left << std::setw(7) << no << std::setw(subjectWidth) << subject
            << std::right << std::setw(15) << marks << std::setw(15) << maximum
            << std::setw(10) << percent << ' ' << std::setw(5) << grade;
        return out.str();
    }

    void appendLine(const std::string &text) {
        pages.back() += textCommand(text, 42, y);
        y -= 15;
    }

    void tableHeading() {
        appendLine(row("No.", "Subject", "Marks", "Max", "Percent", "Grade"));
        appendLine(std::string(82, '-'));
    }

    void newPage() {
        pages.emplace_back();
        pages.back() += textCommand("UNIVERSITY STUDENT REPORT CARD", 42, 800, true);
        pages.back() += "0.35 0.48 0.65 RG 0.8 w 42 788 m 553 788 l S\n";
        y = 763;
        appendLine("Roll No: " + std::to_string(rollNo));
        appendLine("");
        if (inTable) tableHeading();
    }

    void line(const std::string &text) {
        if (y < 65) newPage();
        appendLine(text);
    }

public:
    explicit Document(int roll) : rollNo(roll), y(0), inTable(false) {
        newPage();
    }

    void addText(const std::string &text) {
        // Wrap long student details instead of clipping them at the page edge.
        for (const auto &part : wrap(printableText(text), columns)) line(part);
    }

    void beginSubjects() {
        if (y < 95) newPage();
        inTable = true;
        tableHeading();
    }

    void addSubject(std::size_t index, const std::string &name, float marks,
                    float maximum, float percent, const std::string &grade) {
        auto parts = wrap(printableText(name), subjectWidth);
        // Keep a wrapped row together when it can fit on a fresh page.
        if (y < 65 || parts.size() > static_cast<std::size_t>((y - 65) / 15 + 1))
            newPage();
        line(row(std::to_string(index), parts.front(),
                 number(marks), number(maximum), number(percent, true), grade));
        // Continue long names on additional rows, with the numbers shown once.
        for (std::size_t i = 1; i < parts.size(); ++i)
            line(row("", parts[i], "", "", "", ""));
    }

    void endSubjects() {
        inTable = false;
        line(std::string(82, '-'));
        if (y < 125) newPage();
    }

    // Write a minimal PDF 1.4 document with a page tree, standard fonts,
    // content streams, and byte-accurate cross-reference offsets.
    bool write(std::ostream &out) const {
        const std::size_t count = 4 + 2 * pages.size();
        std::vector<std::streamoff> offsets(count + 1);
        auto object = [&](std::size_t id, const std::string &body) {
            offsets[id] = out.tellp();
            out << id << " 0 obj\n" << body << "\nendobj\n";
        };

        out.imbue(std::locale::classic());
        out << "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
        object(1, "<< /Type /Catalog /Pages 2 0 R >>");
        std::ostringstream kids;
        kids << "<< /Type /Pages /Count " << pages.size() << " /Kids [";
        for (std::size_t i = 0; i < pages.size(); ++i)
            kids << 5 + 2 * i << " 0 R ";
        kids << "] >>";
        object(2, kids.str());
        object(3, "<< /Type /Font /Subtype /Type1 /BaseFont /Courier /Encoding /WinAnsiEncoding >>");
        object(4, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>");

        for (std::size_t i = 0; i < pages.size(); ++i) {
            std::size_t pageId = 5 + 2 * i;
            object(pageId, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842]"
                   " /Resources << /Font << /F1 3 0 R /F2 4 0 R >> >> /Contents " +
                   std::to_string(pageId + 1) + " 0 R >>");
            std::string stream = pages[i] + textCommand(
                "Page " + std::to_string(i + 1) + " of " + std::to_string(pages.size()),
                42, 35);
            object(pageId + 1, "<< /Length " + std::to_string(stream.size()) +
                   " >>\nstream\n" + stream + "endstream");
        }

        std::streamoff xref = out.tellp();
        if (xref < 0) return false;
        out << "xref\n0 " << count + 1 << "\n0000000000 65535 f \n";
        for (std::size_t i = 1; i <= count; ++i) {
            if (offsets[i] < 0 || offsets[i] > 9999999999LL) return false;
            out << std::setw(10) << std::setfill('0') << offsets[i]
                << " 00000 n \n";
        }
        out << "trailer\n<< /Size " << count + 1 << " /Root 1 0 R >>\n"
            << "startxref\n" << xref << "\n%%EOF\n";
        return static_cast<bool>(out);
    }
};

} // namespace ReportPdf

#endif
