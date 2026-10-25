#include "yapl/JSON.hpp"
#include <cstddef>
#include <cstdint>
#include <variant>

namespace yapl {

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
} // namespace yapl
