//
// Created by lenin on 07.03.2026.
//

#pragma once
#include "yapl/JSON.hpp"
#include <cstddef>

namespace yapl {

struct Position {
  std::size_t line;
  std::size_t character;

  operator JSON() const {
    return {
        {"line", this->line},
        {"character", this->character},
    };
  }
};

struct Range {
  Position start;
  Position end;

  operator JSON() const {
    return {
        {"start", this->start},
        {"end", this->end},
    };
  }
};

struct Location {
  std::size_t file_id;
  Range range;

  operator JSON() const {
    return {
        {"file_id", this->file_id},
        {"range", this->range},
    };
  };
};

} // namespace yapl
