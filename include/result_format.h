#pragma once

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

// Measure projected values before printing so joins can stream their matches.
class ResultFormat {
    using Row = std::vector<std::string>;
    std::vector<std::size_t> widths;

public:
    explicit ResultFormat(const Row& header) : widths(header.size()) {
        measure(header);
    }

    void measure(const Row& row) {
        for (std::size_t i = 0; i < widths.size(); ++i)
            widths[i] = std::max(widths[i], row.at(i).size());
    }

    void print(const Row& row) const {
        std::cout << '|';
        for (std::size_t i = 0; i < widths.size(); ++i) {
            const auto& value = row.at(i);
            std::cout << ' ' << value << std::string(widths[i] - value.size(), ' ') << " |";
        }
        std::cout << '\n';
    }
};
