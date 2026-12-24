//
// Created by Максим Литвиненко on 27.08.2025.
//

#pragma once
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "ByteCode.hpp"
#include "yapl/Position.hpp"


namespace yapl {
class Value;
class Variable;

enum class ParamKind {
  PositionalOrKeyword,
  KeywordOnly,
	Args, 
	Kwargs,
};

struct Parameter {
  std::string name;
  ParamKind kind;
  bool has_default;
  std::size_t default_const_index;
  std::size_t local_index;

  [[nodiscard]] std::vector<std::byte> Serialize() const;
  [[nodiscard]] static Parameter Deserialize(const std::vector<std::byte>& bytes, std::size_t& offset);

  operator yapl::JSON() const;
};

enum class ExportKind : std::uint8_t
{
  LOCAL,
  NAME,
};

struct Export
{
  ExportKind kind;
  std::size_t index;
  std::string name;

  [[nodiscard]] std::vector<std::byte> Serialize() const;
  [[nodiscard]] static Export Deserialize(const std::vector<std::byte>& bytes, std::size_t& offset);

  operator yapl::JSON() const;
};

struct CodeObject // TODO: add a kind field to differentiate from functions and modules
{
	bool module = true;
  std::vector<OpCode> op_codes;

  std::string name;
	Location declaration_location;
  std::vector<std::shared_ptr<Value>> constants;

  std::vector<std::string> locals;
  std::vector<std::string> names;
  std::vector<Parameter> params;
  std::vector<Export> exports;

	// Locations in the vector depend on the opcode, but almost always are just its operands
	std::unordered_map<std::size_t, std::vector<Location>> source_map; // OpCode index : Source file location


  [[nodiscard]] std::vector<std::byte> Serialize() const;
  [[nodiscard]] static CodeObject Deserialize(const std::vector<std::byte>& bytes, std::size_t& offset);

	auto Print(std::ostream& out = std::cout, std::string parent = "") const -> void;
  operator yapl::JSON() const;
};

void print_code_object(const CodeObject& code_object, std::ostream& output = std::cout);


}
