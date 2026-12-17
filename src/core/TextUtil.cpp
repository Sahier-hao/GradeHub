// ============================================================
//  TextUtil.cpp
// ============================================================

#include "TextUtil.h"

#include <ctime>
#include <iomanip>
#include <sstream>

namespace gradehub
{

std::string trimText(const std::string &text)
{
    size_t begin = 0;
    while (begin < text.size() &&
           (text[begin] == ' ' || text[begin] == '\t' ||
            text[begin] == '\r' || text[begin] == '\n'))
        ++begin;
    size_t end = text.size();
    while (end > begin &&
           (text[end - 1] == ' ' || text[end - 1] == '\t' ||
            text[end - 1] == '\r' || text[end - 1] == '\n'))
        --end;
    return text.substr(begin, end - begin);
}

std::string toLowerAscii(const std::string &text)
{
    std::string out = text;
    for (size_t i = 0; i < out.size(); ++i)
    {
        if (out[i] >= 'A' && out[i] <= 'Z')
            out[i] = static_cast<char>(out[i] - 'A' + 'a');
    }
    return out;
}

std::string utf8Bom()
{
    return std::string("\xEF\xBB\xBF");
}

bool hasUtf8Bom(const std::string &text)
{
    return text.size() >= 3 &&
           static_cast<unsigned char>(text[0]) == 0xEF &&
           static_cast<unsigned char>(text[1]) == 0xBB &&
           static_cast<unsigned char>(text[2]) == 0xBF;
}

std::string ensureUtf8Bom(const std::string &text)
{
    return hasUtf8Bom(text) ? text : utf8Bom() + text;
}

std::string sanitizeTsvField(const std::string &text)
{
    std::string out = text;
    for (size_t i = 0; i < out.size(); ++i)
    {
        if (out[i] == '\t' || out[i] == '\r' || out[i] == '\n')
            out[i] = ' ';
    }
    return out;
}

std::vector<std::string> splitTsvLine(const std::string &line)
{
    std::vector<std::string> fields;
    std::string current;
    for (size_t i = 0; i < line.size(); ++i)
    {
        if (line[i] == '\t')
        {
            fields.push_back(current);
            current.clear();
        }
        else
        {
            current.push_back(line[i]);
        }
    }
    fields.push_back(current);
    return fields;
}

namespace
{

bool localTimeNow(std::tm &out)
{
    std::time_t current = std::time(0);
#ifdef _MSC_VER
    return localtime_s(&out, &current) == 0;
#else
    std::tm *local = std::localtime(&current);
    if (local == 0)
        return false;
    out = *local;
    return true;
#endif
}

} // namespace

std::string formatNowStamp()
{
    std::tm local;
    if (!localTimeNow(local))
        return "unknown_time";
    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", &local) == 0)
        return "unknown_time";
    return buffer;
}

std::string formatNowReadable()
{
    std::tm local;
    if (!localTimeNow(local))
        return "未知时间";
    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &local) == 0)
        return "未知时间";
    return buffer;
}

int displayWidth(const std::string &text)
{
    int width = 0;
    size_t i = 0;
    while (i < text.size())
    {
        unsigned char c = static_cast<unsigned char>(text[i]);
        unsigned int cp = c;
        int len = 1;
        if (c < 0x80)
        {
            cp = c;
            len = 1;
        }
        else if ((c >> 5) == 0x6)
        {
            cp = c & 0x1F;
            len = 2;
        }
        else if ((c >> 4) == 0xE)
        {
            cp = c & 0x0F;
            len = 3;
        }
        else if ((c >> 3) == 0x1E)
        {
            cp = c & 0x07;
            len = 4;
        }

        for (int k = 1; k < len && i + static_cast<size_t>(k) < text.size(); ++k)
            cp = (cp << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3F);
        i += static_cast<size_t>(len);

        if ((cp >= 0x1100 && cp <= 0x115F) ||
            (cp >= 0x2E80 && cp <= 0xA4CF) ||
            (cp >= 0xAC00 && cp <= 0xD7A3) ||
            (cp >= 0xF900 && cp <= 0xFAFF) ||
            (cp >= 0xFE30 && cp <= 0xFE4F) ||
            (cp >= 0xFF00 && cp <= 0xFF60) ||
            (cp >= 0xFFE0 && cp <= 0xFFE6) ||
            (cp >= 0x1F300 && cp <= 0x1FAFF))
            width += 2;
        else
            width += 1;
    }
    return width;
}

std::string padRight(const std::string &text, int width)
{
    std::string out = text;
    int current = displayWidth(text);
    while (current < width)
    {
        out += ' ';
        ++current;
    }
    return out;
}

std::string formatFixed(double value, int precision)
{
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << value;
    return oss.str();
}

std::string sanitizeFileName(const std::string &text)
{
    std::string out = text;
    for (size_t i = 0; i < out.size(); ++i)
    {
        char c = out[i];
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|' || c == ' ' ||
            c == '\t' || c == '\n' || c == '\r')
            out[i] = '_';
    }
    return out.empty() ? "report" : out;
}

std::string escapeHtml(const std::string &text)
{
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i)
    {
        switch (text[i])
        {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        case '"':
            out += "&quot;";
            break;
        case '\'':
            out += "&#39;";
            break;
        default:
            out += text[i];
        }
    }
    return out;
}

} // namespace gradehub
