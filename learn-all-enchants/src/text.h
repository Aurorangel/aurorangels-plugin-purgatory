#pragma once

// small text helpers shared by the blocklist and the scanner.

namespace learnallenchants::text
{
    inline std::string to_lower(std::string_view a_text)
    {
        std::string out(a_text);
        std::ranges::transform(out, out.begin(),
            [](unsigned char a_c) { return static_cast<char>(std::tolower(a_c)); });
        return out;
    }

    // removes spaces at both ends.
    inline std::string trim(std::string a_text)
    {
        const auto is_space = [](unsigned char a_c) { return std::isspace(a_c) != 0; };
        while (!a_text.empty() && is_space(static_cast<unsigned char>(a_text.back()))) {
            a_text.pop_back();
        }
        std::size_t start = 0;
        while (start < a_text.size() && is_space(static_cast<unsigned char>(a_text[start]))) {
            ++start;
        }
        return a_text.substr(start);
    }

    // keeps only letters and single spaces: "Resist Fire 20%" -> "resist fire".
    inline std::string normalize_name(std::string_view a_name)
    {
        std::string out;
        for (unsigned char c : to_lower(a_name)) {
            if (std::isalpha(c)) {
                out.push_back(static_cast<char>(c));
            } else if (!out.empty() && out.back() != ' ') {
                out.push_back(' ');
            }
        }
        return trim(out);
    }
}
