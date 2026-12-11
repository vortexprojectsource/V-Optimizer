#pragma once
#include <string>
#include <sstream>
#include <locale>

inline std::string ExtractJsonString(const std::string& json, const std::string& key) {
    std::string pattern = "\"" + key + "\":";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return "";
    pos += pattern.length();
    while (pos < json.length() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) {
        pos++;
    }
    if (pos >= json.length() || json[pos] != '"') return "";
    pos++; // skip opening quote

    std::string result;
    bool escaped = false;
    while (pos < json.length()) {
        char c = json[pos++];
        if (escaped) {
            if (c == '"') result += '"';
            else if (c == '\\') result += '\\';
            else if (c == '/') result += '/';
            else if (c == 'b') result += '\b';
            else if (c == 'f') result += '\f';
            else if (c == 'n') result += '\n';
            else if (c == 'r') result += '\r';
            else if (c == 't') result += '\t';
            else result += c;
            escaped = false;
        } else {
            if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                return result; // End of string
            } else {
                result += c;
            }
        }
    }
    return result;
}

inline std::string ExtractJsonObject(const std::string& json, const std::string& key) {
    std::string pattern = "\"" + key + "\":";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return "";
    pos += pattern.length();
    while (pos < json.length() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) {
        pos++;
    }
    if (pos >= json.length() || json[pos] != '{') return "";
    size_t start = pos;
    int depth = 0;
    bool inStr = false;
    bool escaped = false;
    while (pos < json.length()) {
        char c = json[pos++];
        if (inStr) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inStr = false;
            }
        } else {
            if (c == '"') {
                inStr = true;
            } else if (c == '{') {
                depth++;
            } else if (c == '}') {
                depth--;
                if (depth == 0) {
                    return json.substr(start, pos - start);
                }
            }
        }
    }
    return "";
}

inline int ExtractJsonInt(const std::string& json, const std::string& key, int defaultVal = 0) {
    std::string pattern = "\"" + key + "\":";
    size_t start = json.find(pattern);
    if (start == std::string::npos) return defaultVal;
    start += pattern.length();
    while (start < json.length() && (json[start] == ' ' || json[start] == '\t' || json[start] == '"')) start++;
    try {
        return std::stoi(json.substr(start));
    } catch (...) {
        return defaultVal;
    }
}

inline bool ExtractJsonBool(const std::string& json, const std::string& key, bool defaultVal = false) {
    std::string pattern = "\"" + key + "\":";
    size_t start = json.find(pattern);
    if (start == std::string::npos) return defaultVal;
    start += pattern.length();
    while (start < json.length() && (json[start] == ' ' || json[start] == '\t' || json[start] == '"')) start++;
    if (json.compare(start, 4, "true") == 0) return true;
    if (json.compare(start, 5, "false") == 0) return false;
    if (start < json.length() && json[start] == '1') return true;
    if (start < json.length() && json[start] == '0') return false;
    return defaultVal;
}

inline float ExtractJsonFloat(const std::string& json, const std::string& key, float defaultVal = 0.0f) {
    std::string pattern = "\"" + key + "\":";
    size_t start = json.find(pattern);
    if (start == std::string::npos) return defaultVal;
    start += pattern.length();
    while (start < json.length() && (json[start] == ' ' || json[start] == '\t' || json[start] == '"')) start++;
    if (start >= json.length()) return defaultVal;
    std::istringstream iss(json.substr(start));
    iss.imbue(std::locale::classic());
    float val = defaultVal;
    if (iss >> val) return val;
    return defaultVal;
}

inline std::wstring EscapeJsonWString(const std::wstring& input) {
    std::wstring out;
    out.reserve(input.size() + 8);
    for (wchar_t c : input) {
        if (c == L'\\') out += L"\\\\";
        else if (c == L'"') out += L"\\\"";
        else if (c == L'\n') out += L"\\n";
        else if (c == L'\r') out += L"\\r";
        else if (c == L'\t') out += L"\\t";
        else if (static_cast<unsigned int>(c) >= 0x20) out += c;
    }
    return out;
}

inline std::wstring Utf8ToWide(const std::string& str) {
    if (str.empty()) return std::wstring();
    int sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.length(), nullptr, 0);
    std::wstring wstr(sizeNeeded, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.length(), &wstr[0], sizeNeeded);
    return wstr;
}
