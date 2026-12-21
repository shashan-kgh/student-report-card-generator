#ifndef REPORT_ENCODING_H
#define REPORT_ENCODING_H

#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>

namespace ReportEncoding {

// Decode UTF-8; preserve an invalid byte as its Latin-1 code point.
inline std::uint32_t nextCodePoint(const std::string &text, std::size_t &pos) {
    unsigned char first = static_cast<unsigned char>(text[pos++]);
    if (first < 0x80) return first;

    unsigned count = first >= 0xC2 && first <= 0xDF ? 1 :
                     first >= 0xE0 && first <= 0xEF ? 2 :
                     first >= 0xF0 && first <= 0xF4 ? 3 : 0;
    if (!count || text.size() - pos < count) return first;
    std::uint32_t value = first & (0x7F >> (count + 1));
    for (unsigned i = 0; i < count; ++i) {
        unsigned char byte = static_cast<unsigned char>(text[pos + i]);
        if ((byte & 0xC0) != 0x80) return first;
        value = (value << 6) | (byte & 0x3F);
    }
    const std::uint32_t minimum[] = {0, 0x80, 0x800, 0x10000};
    if (value < minimum[count] || value > 0x10FFFF ||
        (value >= 0xD800 && value <= 0xDFFF)) return first;
    pos += count;
    return value;
}

inline void writeUnicodeEscape(std::ostream &out, std::uint32_t value) {
    out << "\\u" << std::hex << std::setfill('0') << std::setw(4) << value
        << std::dec << std::setfill(' ');
}

// JSON strings are ASCII on disk, including escaped Unicode surrogate pairs.
inline std::string jsonString(const std::string &text) {
    std::ostringstream out;
    out << '"';
    for (std::size_t pos = 0; pos < text.size();) {
        std::uint32_t value = nextCodePoint(text, pos);
        if (value == '"' || value == '\\') out << '\\' << static_cast<char>(value);
        else if (value >= 0x20 && value <= 0x7E) out << static_cast<char>(value);
        else if (value <= 0xFFFF) writeUnicodeEscape(out, value);
        else {
            value -= 0x10000;
            writeUnicodeEscape(out, 0xD800 + (value >> 10));
            writeUnicodeEscape(out, 0xDC00 + (value & 0x3FF));
        }
    }
    out << '"';
    return out.str();
}

} // namespace ReportEncoding

#endif
