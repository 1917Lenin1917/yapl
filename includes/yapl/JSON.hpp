#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace yapl {

// Constructor accepts a list of pairs { name, value }
// Each value can be a JSON object or a value that can be casted to one of JSON
// field types.

class JSON;
template <class T>
concept JSONable = std::convertible_to<T, JSON>;

using JSONArray = std::vector<JSON>;
using JSONObject = std::map<std::string, JSON>;

class JSON {

public:
	JSON();               // null
  JSON(std::nullptr_t); // null
  JSON(std::int64_t);   // number
  JSON(std::size_t);    // number
  JSON(bool);           // boolean
  JSON(int);            // number
  JSON(double);         // number
  JSON(const char *);   // string
  JSON(std::string);    // string
  JSON(JSONArray);      // array
  JSON(JSONObject);     // object
  JSON(std::initializer_list<std::pair<std::string, JSON>> list);

  template <typename T>
    requires std::convertible_to<T, JSON>
  JSON(const std::vector<T> &values) {
    JSONArray result;
    result.reserve(values.size());

    for (const auto &value : values) {
      result.emplace_back(value);
    }

    this->value = std::move(result);
  }

  template <typename T>
    requires std::convertible_to<T, JSON>
  JSON(const std::unordered_map<std::string, T> &values) {
    JSONObject result;
    for (const auto &[key, value] : values) {
      result.emplace(key, value);
    }

    this->value = std::move(result);
  }

  auto to_string() const -> std::string;
  static auto from_string(const std::string &, std::size_t &) -> JSON;

private:
  using Value = std::variant<std::nullptr_t, bool, std::int64_t, double,
                             std::string, JSONArray, JSONObject>;

  Value value;
};

} // namespace yapl
