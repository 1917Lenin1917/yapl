//
// Created by Максим Литвиненко on 25.08.2025.
//

#pragma once
#include <array>
#include <vector>
#include <string_view>
#include <cstdint>

namespace yapl {

enum OpCode : std::uint32_t {
  NOP,
  RETURN,
  HALT,
  POP, // Pops from the stack

  LOAD_CONST,
  LOAD_UNDEF, // pushes undefined to stack

  MAKE_ARR,
  MAKE_TYPE,
  MAKE_FUNC,
  MAKE_DICT,

  KW_CALL, // call when we have key arguments like op="+"
  CALL,
  CALL_METHOD,
  KW_CALL_METHOD,

  GET_PROPERTY,
  SET_PROPERTY,

  GET_ITER,
  FOR_ITER,

  INIT_VAR,   // sets `is_tdz` to false and assigns value from stack top
  DEINIT_VAR, // sets `is_tdz` to true

  LOAD_GLOBAL,
  STORE_GLOBAL,

  LOAD_BUILTIN,
  STORE_BUILTIN,

  LOAD_LOCAL,
  STORE_LOCAL,

  LOAD_NAME,
  STORE_NAME,

  LOAD_MODULE,
  IMPORT_NAME,

  UNARY_OP,
  BINARY_OP,

  JMP,
  JMP_IF_FALSE,

  GET_INDEX,
  SET_INDEX,
};

enum UnaryOp {
  POS,  // +
  NEG, // -
  NOT,   // !
};

enum BinaryOp {
  ADD,    // +
  SUB,    // -
  MUL,    // *
  MOD,    // %
  DIV,    // /
  EQ,     // ==
  NEQ,    // !=
  LT,     // <
  LQ,     // <=
  GT,     // >
  GQ,     // >=
  OR,     // or
  AND,    // and
};

inline std::string_view unary_op_to_string(UnaryOp unary_op) {
  switch (unary_op) {
		case POS: return "POS";
		case NEG: return "NEG";
		case NOT: return "NOT";
  }
  return "UNKNOWN_BINOP";
}
inline std::string_view binary_op_to_string(BinaryOp binary_op) {
  switch (binary_op) {
    case BinaryOp::ADD: return "ADD";
    case BinaryOp::SUB: return "SUB";
    case BinaryOp::MUL: return "MUL";
    case BinaryOp::MOD: return "MOD";
    case BinaryOp::DIV: return "DIV";
    case BinaryOp::EQ:  return "EQ";
    case BinaryOp::NEQ: return "NEQ";
    case BinaryOp::LT:  return "LT";
    case BinaryOp::LQ:  return "LQ";
    case BinaryOp::GT:  return "GT";
    case BinaryOp::GQ:  return "GQ";
    case BinaryOp::OR:  return "OR";
    case BinaryOp::AND: return "AND";
  }
  return "UNKNOWN_BINOP";
}

enum class OperandKind {
	Count = 0,
	ConstantIndex,
	LocalIndex,
	NameIndex,
	JumpOffset,
	UnaryOperator,
	BinaryOperator,
};
using enum OperandKind;

struct OperandInfo {
	OperandKind kind;
	std::string_view name = {};
};

struct OpcodeInfo {
	std::string_view name;
	std::vector<OperandInfo> operands;
};

inline const auto OPCODE_METADATA = std::to_array<OpcodeInfo>({
		{ "NOP",            {                                                         } },
		{ "RETURN",         {                                                         } },
		{ "HALT",           {                                                         } },
		{ "POP",            {                                                         } },
		{ "LOAD_CONST",     { {ConstantIndex}                                         } },
		{ "LOAD_UNDEF",     {                                                         } },
		{ "MAKE_ARR",       { {Count, "elements"  }                                   } },
		{ "MAKE_TYPE",      { {NameIndex, "name"  }, {Count, "methods"}               } },
		{ "MAKE_FUNC",      {                                                         } },
		{ "MAKE_DICT",      { {Count, "pairs"     }                                   } },
		{ "KW_CALL",        { {Count, "pos"       }, {Count, "kw"}                    } },
		{ "CALL",           { {Count, "pos"       },                                  } },
		{ "CALL_METHOD",    { {NameIndex, "method"}, {Count, "pos"}                   } },
		{ "KW_CALL_METHOD", { {NameIndex, "method"}, {Count, "pos"},    {Count, "kw"} } },
		{ "GET_PROPERTY",   { {NameIndex}                                             } },
		{ "SET_PROPERTY",   { {NameIndex}                                             } },
		{ "GET_ITER",       {                                                         } },
		{ "FOR_ITER",       { {JumpOffset}                                            } },
		{ "INIT_VAR",       { {LocalIndex}                                            } },
		{ "DEINIT_VAR",     { {LocalIndex}                                            } },
		{ "LOAD_GLOBAL",    { {LocalIndex}                                            } },
		{ "STORE_GLOBAL",   { {LocalIndex}                                            } },
		{ "LOAD_BUILTIN",   { {NameIndex}                                             } },
		{ "STORE_BUILTIN",  { {NameIndex}                                             } },
		{ "LOAD_LOCAL",     { {LocalIndex}                                            } },
		{ "STORE_LOCAL",    { {LocalIndex}                                            } },
		{ "LOAD_NAME",      { {NameIndex}                                             } },
		{ "STORE_NAME",     { {NameIndex}                                             } },
		{ "LOAD_MODULE",    {                                                         } },
		{ "IMPORT_NAME",    { {NameIndex}                                             } },
		{ "UNARY_OP",       { {UnaryOperator}                                         } },
		{ "BINARY_OP",      { {BinaryOperator}                                        } },
		{ "JMP",            { {JumpOffset}                                            } },
		{ "JMP_IF_FALSE",   { {JumpOffset}                                            } },
		{ "GET_INDEX",      {                                                         } },
		{ "SET_INDEX",      {                                                         } },
});


}
