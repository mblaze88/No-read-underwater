#pragma once
#include <istream>
#include <string>

struct Settings
{
    bool underwater = true;
    bool air = true;
    bool combat = true;
    bool darkness = true;
    float darknessLevel = 15.f;  // light below this (0-150) is too dark

    std::string textUnderwater = "You can't read underwater.";
    std::string textAir = "You can't read while in the air.";
    std::string textCombat = "You can't read during combat.";
    std::string textDarkness = "It's too dark to read.";
};

inline std::string Trim(const std::string& s)
{
    const auto a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}

inline bool ParseSwitch(const std::string& v, bool& out)
{
    if (v == "1" || v == "true" || v == "on") { out = true; return true; }
    if (v == "0" || v == "false" || v == "off") { out = false; return true; }
    return false;
}

// Reads "key = value" lines. Returns the number of lines it could not understand.
// Anything missing from the file keeps its default.
inline int ReadSettings(std::istream& in, Settings& s)
{
    int bad = 0;
    bool first = true;
    for (std::string line; std::getline(in, line);) {
        if (first && line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3);  // Notepad's UTF-8 mark
        first = false;
        line = Trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '[') continue;

        const auto eq = line.find('=');
        if (eq == std::string::npos) { ++bad; continue; }
        const auto key = Trim(line.substr(0, eq));
        const auto value = Trim(line.substr(eq + 1));

        bool ok = true;
        if (key == "block_underwater") ok = ParseSwitch(value, s.underwater);
        else if (key == "block_air") ok = ParseSwitch(value, s.air);
        else if (key == "block_combat") ok = ParseSwitch(value, s.combat);
        else if (key == "block_darkness" || key == "block_dark") ok = ParseSwitch(value, s.darkness);
        else if (key == "darkness_level" || key == "darkness") {  // "darkness": older INI
            try { s.darknessLevel = std::stof(value); }
            catch (const std::exception&) { ok = false; }
        }
        else if (key == "text_underwater") s.textUnderwater = value;
        else if (key == "text_air") s.textAir = value;
        else if (key == "text_combat") s.textCombat = value;
        else if (key == "text_darkness") s.textDarkness = value;
        else ok = false;

        if (!ok) ++bad;
    }
    return bad;
}
