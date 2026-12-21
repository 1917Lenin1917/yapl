#include "yapl/JSON.hpp"
#include "yapl/Lexer.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>

namespace yapl {

JSON::JSON() : value(nullptr) {}
JSON::JSON(std::nullptr_t o) : value(std::move(o)) {}
JSON::JSON(std::int64_t o) : value(std::move(o)) {}
JSON::JSON(std::size_t o) : value(std::move((std::int64_t)o)) {}
JSON::JSON(bool o) : value(std::move(o)) {}
JSON::JSON(int o) : value(std::move(o)) {}
JSON::JSON(double o) : value(std::move(o)) {}
JSON::JSON(const char *o) : value(std::move(std::string(o))) {}
JSON::JSON(std::string o) : value(std::move(o)) {}
JSON::JSON(JSONArray o) : value(std::move(o)) {}
JSON::JSON(JSONObject o) : value(std::move(o)) {}
JSON::JSON(std::initializer_list<std::pair<std::string, JSON>> list) {
  JSONObject result;

  for (const auto &[key, value] : list) {
    result.insert_or_assign(key, JSON{value});
  }

  this->value = std::move(result);
}

auto JSON::to_string() const -> std::string {
  return std::visit(
      [](const auto &value) -> std::string {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::same_as<T, std::nullptr_t>) {
          return "null";
        }
        if constexpr (std::same_as<T, bool>) {
          return value ? "true" : "false";
        }
        if constexpr (std::same_as<T, std::int64_t>) {
          return std::to_string(value);
        }
        if constexpr (std::same_as<T, double>) {
          return std::to_string(value);
        }
        if constexpr (std::same_as<T, std::string>) {
          return '"' + value + '"';
        }
        if constexpr (std::same_as<T, JSONArray>) {
          std::string result = "[";
          for (const auto &item : value) {
            result += item.to_string();
            result += ",";
          }

          if (result[result.length() - 1] == ',')
            result.erase(result.end() - 1, result.end());

          return result + "]";
        }
        if constexpr (std::same_as<T, JSONObject>) {
          std::string result = "{";
          for (const auto &[key, item] : value) {
            result += '"' + key + '"' + ':';
            result += item.to_string();
            result += ",";
          }

          if (result[result.length() - 1] == ',')
            result.erase(result.end() - 1, result.end());

          return result + "}";
        }
      },
      this->value);
}

auto parse_raw_string(const std::string &input, std::size_t &index)
    -> std::string {
  std::string out;

  // TODO: maybe rewrite this later to be more optimal?
  index++; // skip "
  for (; index < input.size(); index++) {
    if (input[index] == '"') {
      index++;
      break;
    }
    out += input[index];
  }

  return out;
}

auto parse_string(const std::string &input, std::size_t &index) -> JSON {
  auto out = parse_raw_string(input, index);

  return JSON{std::move(out)};
};

auto parse_number(const std::string &input, std::size_t &index) -> JSON {
  std::string out;
  bool is_double = false;
  for (; index < input.size(); index++) {
    if (input[index] != '.' && !is_numeric(input[index]) && input[index] != '-')
      break;
    if (input[index] == '.')
      is_double = true;

    out += input[index];
  }

  if (is_double)
    return JSON{std::stod(out)};

  return JSON{static_cast<std::int64_t>(std::stoll(out))};
};

auto parse_true(const std::string &input, std::size_t &index) -> JSON {
  index += 4;

  return JSON{true};
}
auto parse_false(const std::string &input, std::size_t &index) -> JSON {
  index += 5;

  return JSON{false};
}
auto parse_null(const std::string &input, std::size_t &index) -> JSON {
  index += 4;

  return JSON{nullptr};
}

auto parse_array(const std::string &input, std::size_t &index) -> JSON {
  JSONArray result;

  index++; // skip [

  for (; index < input.size();) {
    if (input[index] == ']') {
      index++;
      break;
    }

    if (input[index] == ',' ||
        std::isspace(static_cast<unsigned char>(input[index]))) {
      index++;
      continue;
    }

    result.push_back(JSON::from_string(input, index));
  }

  return JSON{std::move(result)};
}
auto parse_object(const std::string &input, std::size_t &index) -> JSON {
  JSONObject result;

  index++; // skip {

  for (; index < input.size();) {
    if (input[index] == '}') {
      index++;
      break;
    }

    if (input[index] == ',' || input[index] == ':' ||
        std::isspace(static_cast<unsigned char>(input[index]))) {
      index++;
      continue;
    }

    auto key = parse_raw_string(input, index);
    auto value = JSON::from_string(input, index);

    result.emplace(std::move(key), std::move(value));
  }

  return JSON{std::move(result)};
}

auto JSON::from_string(const std::string &input, std::size_t &index) -> JSON {
  // go char by char
  // if char = {   => parse object
  // if char = [   => parse array
  // if char = "   => parse string
  // if char = t   => parse true
  // if char = f   => parse false
  // if char = n   => parse null
  // if char = num => parse number

  while (index < input.size()) {
    char c = input[index];

    switch (c) {
    case '{': {
      return parse_object(input, index);
      break;
    }
    case '[': {
      return parse_array(input, index);
    }
    case 't': {
      return parse_true(input, index);
    }
    case 'f': {
      return parse_false(input, index);
    }
    case 'n': {
      return parse_null(input, index);
    }
    case '"': {
      return parse_string(input, index);
    }
    default: {
      if (is_numeric(c)) {
        return parse_number(input, index);
      }
      index++; // probably wrong but for now just skip an unknown char
    }
    }
  }
  return JSON{};
}
} // namespace yapl
