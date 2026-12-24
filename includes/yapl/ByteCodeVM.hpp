//
// Created by Максим Литвиненко on 25.08.2025.
//

#pragma once
#include <filesystem>
#include <memory>
#include <stack>
#include <unordered_map>
#include <vector>

#include "ByteCode.hpp"
#include "Variable.hpp"
#include "values/Value.hpp"

namespace yapl {
struct CodeObject;

struct Frame {
  std::shared_ptr<CodeObject> code_object;
  std::size_t locals_index, locals_amount;
  std::unordered_map<std::string, std::shared_ptr<Variable>> names;

  std::shared_ptr<Frame> globals;

	std::size_t instruction_pointer;
};

class ByteCodeVM {
public:
  ByteCodeVM(const std::filesystem::path &path);

  ~ByteCodeVM() {
    for (const auto type : m_Types)
      delete type;
  }

  void Run();
  void Run(const CodeObject &co);

  std::size_t m_Idx = 0;
  std::stack<std::shared_ptr<Value>> m_Stack;
  std::vector<std::shared_ptr<Variable>> m_Locals;
  std::vector<std::shared_ptr<Frame>> m_FrameStack;
  std::vector<TypeObject *> m_Types;

  std::unordered_map<std::string, std::shared_ptr<Frame>> modules;

  std::filesystem::path base_path;

	std::ostream* out = &std::cout;

private:
  void HandleUnaryOp(UnaryOp compare_type);
  void HandleBinaryOp(BinaryOp compare_type);

  void InvokeFunction(const VPtr &callable, std::size_t positional_count,
                      std::size_t keyword_count);

  void LoadModule(const std::string &module_name);
};

} // namespace yapl
