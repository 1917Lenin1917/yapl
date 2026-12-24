//
// Created by Максим Литвиненко on 26.08.2025.
//

#include "yapl/ByteCodeVM.hpp"

#include <algorithm>
#include <yapl/Lexer.hpp>
#include <yapl/Parser.hpp>
#include <yapl/values/ArrayValue.hpp>
#include <yapl/values/UserDefinedValue.hpp>

#include "yapl/ByteCode.hpp"
#include "yapl/CodeObject.hpp"
#include "yapl/Diagnostics.hpp"
#include "yapl/Module.hpp"
#include "yapl/values/ArrayValue.hpp"
#include "yapl/values/BuiltinFunctionValue.hpp"
#include "yapl/values/CodeObjectValue.hpp"
#include "yapl/values/DictValue.hpp"
#include "yapl/values/FunctionValue.hpp"
#include "yapl/values/ModuleValue.hpp"
#include "yapl/values/TypeObject.hpp"
#include "yapl/values/TypeObjectValue.hpp"
#include "yapl/values/UndefinedValue.hpp"
#include "yapl/values/Value.hpp"
#include "yapl/Resolver.hpp"

#ifdef __linux__
#include <csignal>
#define DEBUG std::raise(SIGINT);
#endif
#ifdef __APPLE__
#include <csignal>
#define DEBUG std::raise(SIGINT);
#endif
#ifdef __MINGW32__
#define DEBUG __debugbreak();
#endif
#ifdef _MSC_VER
#define DEBUG __debugbreak();
#endif

namespace yapl {

void print(ByteCodeVM &VM) {
  std::string sep = " ";
  std::string end = "\n";

  const auto [args, kwargs] = get_args_kwargs(VM);
  const auto sep_str = mk_str("sep");
  const auto end_str = mk_str("end");

  if (kwargs->value.contains(sep_str))
    sep = static_cast<StringValue *>(kwargs->value.at(sep_str).get())->value;
  if (kwargs->value.contains(end_str))
    end = static_cast<StringValue *>(kwargs->value.at(end_str).get())->value;

  for (std::size_t i = 0; i < args->value.size(); i++) {
    *VM.out << args->value[i]->print();
    if (i != args->value.size() - 1)
      *VM.out << sep;
  }
  *VM.out << end;
}

void input(ByteCodeVM &VM) {
  const auto [args, kwargs] = get_args_kwargs(VM);

  std::string input;
  std::cin >> input;

  VM.m_Stack.push(mk_str(input));
}

ByteCodeVM::ByteCodeVM(const std::filesystem::path &path) : base_path(path) {
  m_Locals.reserve(4096);
  m_FrameStack.reserve(4096);

  const auto frame = std::make_shared<Frame>();
  frame->globals = frame;

  modules["__builtins__"] = frame;

  m_FrameStack.push_back(frame);

  frame->names["print"] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::BUILTIN_FUNCTION,
                                 mk_builtin("print", print),
                                 "__main__",
                                 "print",
                                 false);
  frame->names["input"] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::BUILTIN_FUNCTION,
                                 mk_builtin("input", input),
                                 "__main__",
                                 "input",
                                 false);
  frame->names[IntegerTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(IntegerTypeObject),
                                 "__main__",
                                 IntegerTypeObject->name,
                                 false);
  frame->names[FloatTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(FloatTypeObject),
                                 "__main__",
                                 FloatTypeObject->name,
                                 false);
  frame->names[ArrayTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(ArrayTypeObject),
                                 "__main__",
                                 ArrayTypeObject->name,
                                 false);
  frame->names[BooleanTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(BooleanTypeObject),
                                 "__main__",
                                 BooleanTypeObject->name,
                                 false);
  frame->names[StringTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(StringTypeObject),
                                 "__main__",
                                 StringTypeObject->name,
                                 false);
  frame->names[TypeObjectTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(TypeObjectTypeObject),
                                 "__main__",
                                 TypeObjectTypeObject->name,
                                 false);
  frame->names[DictTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(DictTypeObject),
                                 "__main__",
                                 DictTypeObject->name,
                                 false);
  frame->names[FunctionTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(FunctionTypeObject),
                                 "__main__",
                                 FunctionTypeObject->name,
                                 false);
  frame->names[SizeIteratorTypeObject->name] =
      std::make_shared<Variable>(true,
                                 VALUE_TYPE::TYPE,
                                 mk_type(SizeIteratorTypeObject),
                                 "__main__",
                                 SizeIteratorTypeObject->name,
                                 false);
}

static std::shared_ptr<Variable>
FindInFrame(Frame &frame, const std::string &name,
            const std::vector<std::shared_ptr<Variable>> &locals) {
  if (frame.names.contains(name))
    return frame.names.at(name);
  for (std::size_t i = 0; i < frame.locals_amount; i++) {
    auto local = locals.at(frame.locals_index + i);
    if (local->name == name)
      return local;
  }
  return nullptr;
}

void ByteCodeVM::Run(const CodeObject &code) {
  std::size_t idx = 0;

  while (true) {
    if (idx == code.op_codes.size())
      return;
		m_FrameStack.back()->instruction_pointer = idx;
    const auto op = code.op_codes[idx++];

    switch (op) {
    case JMP: {
      const auto rel = static_cast<int>(code.op_codes[idx++]);
      idx += rel;
      break;
    }
    case JMP_IF_FALSE: {
      const auto val = m_Stack.top();
      m_Stack.pop();

      const auto rel = code.op_codes[idx++];
      if (!val->IsTruthy()) {
        idx += rel;
      }
      break;
    }
    case LOAD_CONST: {
      const auto const_idx = code.op_codes[idx++];
      m_Stack.push(code.constants[const_idx]);
      break;
    }
    case LOAD_UNDEF: {
      m_Stack.push(mk_undefined());
      break;
    }
    case MAKE_ARR: {
      int amount = code.op_codes[idx++];
      std::vector<std::shared_ptr<Value>> values;
      values.reserve(amount);
      for (int i = 0; i < amount; i++) {
        values.push_back(m_Stack.top());
        m_Stack.pop();
      }
      m_Stack.push(mk_arr(std::move(values)));

      break;
    }
    case MAKE_DICT: {
      std::size_t amount = code.op_codes[idx++];

      auto dict = mk_dict();
      for (std::size_t i = 0; i < amount; i++) {
        auto value = m_Stack.top();
        m_Stack.pop();
        auto key = m_Stack.top();
        m_Stack.pop();
        dict->value[key] = value;
      }
      m_Stack.push(dict);

      break;
    }
    case GET_ITER: {
      auto value = m_Stack.top();
      m_Stack.pop();

      auto iter = value->tp->nb_iter(value);
      m_Stack.push(iter);

      break;
    }
    case FOR_ITER: {
      int jmp_amount = static_cast<int>(code.op_codes[idx++]);
      try {
        auto value = m_Stack.top();
        auto next = value->tp->nb_next(value);
        m_Stack.push(next);
      } catch (StopIteration &) {
        m_Stack.pop();
        idx += jmp_amount;
      }
      break;
    }
    case INIT_VAR: {
      const auto &frame = *m_FrameStack.back();

      const auto local_idx = code.op_codes[idx++];
      const auto &var = m_Locals[frame.locals_index + local_idx];
      const auto value = m_Stack.top();
      m_Stack.pop();

      var->is_tdz = false;
      var->value = value;
      break;
    }
    case DEINIT_VAR: {
      auto &frame = *m_FrameStack.back();

      const auto local_idx = code.op_codes[idx++];
      const auto &var = m_Locals[frame.locals_index + local_idx];

      // TODO: this still probably should do something, but only be called at
      // the end of the function scope var->is_tdz = true; var->value = nullptr;
      break;
    }
    case UNARY_OP: {
      HandleUnaryOp(static_cast<UnaryOp>(code.op_codes[idx++]));
      break;
    }
    case BINARY_OP: {
      HandleBinaryOp(static_cast<BinaryOp>(code.op_codes[idx++]));
      break;
    }
    case LOAD_GLOBAL: {
      auto &frame = *m_FrameStack.back();

      // frame.globals is always module the function was defined in
      // TODO: unless we add closures, and function within functions, in which
      // case this might be false
      const auto locals_index = code.op_codes[idx++];
      const auto var = m_Locals[frame.globals->locals_index + locals_index];

      m_Stack.push(var->value);
      break;
    }
    case STORE_GLOBAL: {
      auto &frame = *m_FrameStack.back();

      const auto locals_index = code.op_codes[idx++];
      const auto var = m_Locals[frame.globals->locals_index + locals_index];
      const auto value = m_Stack.top();
      m_Stack.pop();

      var->value = value;
      var->type = value->type;
      break;
    }
    case LOAD_BUILTIN: {
      auto &builtin_frame = *m_FrameStack.at(0);

      const auto name_idx = code.op_codes[idx++];
      const auto &name = code.names[name_idx];

      const auto var = FindInFrame(builtin_frame, name, m_Locals);
      m_Stack.push(var->value);
      break;
    }
    case STORE_BUILTIN: {
      auto &builtin_frame = *m_FrameStack.at(0);

      const auto names_index = code.op_codes[idx++];
      const auto &name = code.names[names_index];

      const auto var = FindInFrame(builtin_frame, name, m_Locals);

      const auto value = m_Stack.top();
      m_Stack.pop();

      if (!var)
        throw std::runtime_error(std::format("Unknown variable {}", name));

      var->value = value;
      var->type = value->type;
      break;
    }
    case LOAD_NAME: {
      auto &frame = *m_FrameStack.back();

      const auto name_idx = code.op_codes[idx++];
      const auto &name = code.names[name_idx];

      if (name == "debug") {
        DEBUG
        break;
      }

      auto var = FindInFrame(frame, name, m_Locals);
      if (!var)
        var = FindInFrame(*frame.globals, name, m_Locals);

      m_Stack.push(var ? var->value : mk_undefined());
      break;
    }
    case LOAD_LOCAL: {
      auto &frame = *m_FrameStack.back();

      const auto locals_index = code.op_codes[idx++];
      const auto var = m_Locals[frame.locals_index + locals_index];
      m_Stack.push(var->value);
      break;
    }
    case STORE_LOCAL: {
      auto &frame = *m_FrameStack.back();

      const auto locals_index = code.op_codes[idx++];
      const auto var = m_Locals[frame.locals_index + locals_index];
      const auto value = m_Stack.top();
      m_Stack.pop();

      var->value = value;
      var->type = value->type;
      break;
    }
    case STORE_NAME: {
      auto &frame = *m_FrameStack.back();

      const auto names_index = code.op_codes[idx++];
      const auto &name = code.names[names_index];

      auto var = FindInFrame(frame, name, m_Locals);
      if (!var)
        var = FindInFrame(*frame.globals, name, m_Locals);

      const auto value = m_Stack.top();
      m_Stack.pop();

      if (!var)
        throw std::runtime_error(std::format("Unknown variable {}", name));

      var->value = value;
      var->type = value->type;
      break;
    }
    case MAKE_FUNC: {
      const auto frame = m_FrameStack.back();

      const auto code_object_value = m_Stack.top();
      const auto casted =
          static_cast<CodeObjectValue *>(code_object_value.get());
      const auto name = casted->code_object->name;
      m_Stack.pop();

      frame->names[name] = std::make_shared<Variable>(Variable{
          .is_const = true,
          .type = VALUE_TYPE::FUNCTION,
          .value = mk_func(name, casted->code_object, frame),
          .module_name = frame->code_object->name,
          .name = name,
          .is_tdz = false,
      });
      break;
    }
    case KW_CALL: {
      const std::uint32_t positional_arg_count = code.op_codes[idx++];
      const std::uint32_t keyword_arg_count = code.op_codes[idx++];

      const auto function_object = m_Stack.top();
      m_Stack.pop();

      InvokeFunction(function_object, positional_arg_count, keyword_arg_count);
      break;
    }
    case CALL: {
      const std::uint32_t positional_arg_count = code.op_codes[idx++];
      const auto function_object = m_Stack.top();
      m_Stack.pop();

      InvokeFunction(function_object, positional_arg_count, 0);
      break;
    }
    case KW_CALL_METHOD: {
      const std::uint32_t names_idx = code.op_codes[idx++];
      const auto method_name = code.names[names_idx];
      const std::uint32_t positional_arg_count = code.op_codes[idx++];
      const std::uint32_t keyword_arg_count = code.op_codes[idx++];

      const auto self = m_Stack.top();
      m_Stack.pop();

      const auto method_it = self->tp->methods.find(method_name);
      if (method_it == self->tp->methods.end())
        throw std::runtime_error(std::format("Type '{}' has no method '{}'",
                                             self->tp->name,
                                             method_name));

      const auto function_object = method_it->second;

      InvokeFunction(function_object, positional_arg_count, keyword_arg_count);
      break;
    }

    case CALL_METHOD: {
      const int names_idx = code.op_codes[idx++];
      const auto method_name = code.names[names_idx];
      const std::uint32_t positional_arg_count = code.op_codes[idx++];

      const auto self = m_Stack.top();
      m_Stack.pop();

      const auto method_it = self->tp->methods.find(method_name);
      if (method_it == self->tp->methods.end())
        throw std::runtime_error(std::format("Type '{}' has no method '{}'",
                                             self->tp->name,
                                             method_name));

      const auto function_object = method_it->second;

      InvokeFunction(function_object, positional_arg_count, 0);
      break;
    }
    case GET_PROPERTY: {
      const auto name_idx = code.op_codes[idx++];
      const auto &attr_name = code.names[name_idx];

      const auto obj = m_Stack.top();
      m_Stack.pop();

      if (!obj->tp->nb_getattr)
        throw std::runtime_error(
            std::format("Type '{}' does not support attribute access",
                        obj->tp->name));

      const auto result = obj->tp->nb_getattr(obj, attr_name);
      m_Stack.push(result);
      break;
    }
    case SET_PROPERTY: {
      const auto name_idx = code.op_codes[idx++];
      const auto &attr_name = code.names[name_idx];

      const auto obj = m_Stack.top();
      m_Stack.pop();
      const auto value = m_Stack.top();
      m_Stack.pop();

      if (!obj->tp->nb_setattr)
        throw std::runtime_error(
            std::format("Type '{}' does not support attribute assignment",
                        obj->tp->name));

      obj->tp->nb_setattr(obj, attr_name, value);
      break;
    }
    case MAKE_TYPE: {
      const auto name_idx = code.op_codes[idx++];
      const auto method_amount = code.op_codes[idx++];
      const auto name = code.names[name_idx];

      const auto frame = m_FrameStack.back();

      std::unordered_map<std::string, VPtr> methods;
      for (std::size_t i = 0; i < method_amount; ++i) {
        const auto method_name = m_Stack.top();
        m_Stack.pop();
        auto casted = static_cast<StringValue *>(method_name.get());
        const auto code_object_value = m_Stack.top();
        m_Stack.pop();

        auto fn =
            mk_func(casted->value,
                    static_cast<CodeObjectValue *>(code_object_value.get())
                        ->code_object,
                    frame);
        methods[casted->value] = fn;
      }

      auto *user_type = new TypeObject{
          .name = name,
          .methods = std::move(methods),
      };

      user_type->nb_make =
          [user_type,
           this](const std::vector<VPtr> &args,
                 const std::unordered_map<std::string, VPtr> &kwargs) -> VPtr {
        const auto instance = std::make_shared<UserDefinedValue>(user_type);
        const auto &constructor = user_type->methods.at("init");

        m_Stack.push(instance); // первый позиционный аргумент: this

        for (const auto &arg : args)
          m_Stack.push(arg);

        for (const auto &[name, value] : kwargs) {
          m_Stack.push(value);
          m_Stack.push(mk_str(name));
        }

        InvokeFunction(constructor, args.size() + 1, kwargs.size());
        return instance;
      };

      init_base_methods(user_type);
      m_Types.push_back(user_type);
      const auto user_type_value = mk_type(user_type);
      frame->names[name] = std::make_shared<Variable>(Variable{
          .is_const = true,
          .type = VALUE_TYPE::TYPE,
          .value = user_type_value,
          .module_name = frame->code_object->name,
          .name = name,
      });

      break;
    }
    case LOAD_MODULE: {
      auto _module_name = m_Stack.top();
      auto module_name = static_cast<StringValue *>(_module_name.get())->value;
      m_Stack.pop();

      LoadModule(module_name);

      break;
    }
    case IMPORT_NAME: {
      auto frame = m_FrameStack.back();

      auto _frame = m_Stack.top();
      auto module_frame = static_cast<ModuleValue *>(_frame.get())->module;

      const std::size_t names_idx = code.op_codes[idx++];
      const std::string name = code.names[names_idx];

      auto export_var = *std::ranges::find_if(
          module_frame->code_object->exports,
          [&name](const Export &_export) { return _export.name == name; });

      auto found =
          export_var.kind == ExportKind::NAME
              ? FindInFrame(*module_frame, export_var.name, m_Locals)
              : m_Locals[module_frame->locals_index + export_var.index];

      frame->names[export_var.name] = std::make_shared<Variable>(
          true,
          found ? found->type : VALUE_TYPE::UNDEFINED,
          found ? found->value : mk_undefined(),
          module_frame->code_object ? module_frame->code_object->name
                                    : "__module__",
          export_var.name);
      break;
    }
    case GET_INDEX: {
      auto index = m_Stack.top();
      m_Stack.pop();
      auto expr = m_Stack.top();
      m_Stack.pop();

      auto result = expr->OperatorIndex(index);
      m_Stack.push(result);
      break;
    }
    case SET_INDEX: {
      auto RHS = m_Stack.top();
      m_Stack.pop();
      auto index = m_Stack.top();
      m_Stack.pop();
      auto expr = m_Stack.top();
      m_Stack.pop();

      expr->OperatorIndexSet(index, RHS);
      break;
    }
    case POP: {
      m_Stack.pop();
      break;
    }

    case RETURN: {
      return;
    }
    case HALT: {
      return;
    }

    default:
      throw std::runtime_error("Unhandled Op");
    }
  }
}

void ByteCodeVM::HandleUnaryOp(UnaryOp compare_type) {
  const auto value = m_Stack.top();
  m_Stack.pop();

  switch (compare_type) {
  case POS: {
    m_Stack.push(value->tp->nb_pos(value));
    break;
  }
  case NEG: {
    m_Stack.push(value->tp->nb_neg(value));
    break;
  }
  case NOT: {
    m_Stack.push(value->tp->nb_not(value));
    break;
  }
  }
}

void ByteCodeVM::HandleBinaryOp(const BinaryOp compare_type) {
  const auto rhs = m_Stack.top();
  m_Stack.pop();
  const auto lhs = m_Stack.top();
  m_Stack.pop();

  binop_fn op, rop;

  switch (compare_type) {
  case ADD:
    op = lhs->tp->nb_add;
    rop = rhs->tp->nb_add;
    break;
  case MUL:
    op = lhs->tp->nb_mul;
    rop = rhs->tp->nb_mul;
    break;
  case SUB:
    op = lhs->tp->nb_sub;
    rop = rhs->tp->nb_sub;
    break;
  case DIV:
    op = lhs->tp->nb_div;
    rop = rhs->tp->nb_div;
    break;
  case MOD:
    op = lhs->tp->nb_mod;
    rop = rhs->tp->nb_mod;
    break;
  case LT:
    op = lhs->tp->nb_lt;
    rop = rhs->tp->nb_lt;
    break;
  case GT:
    op = lhs->tp->nb_gt;
    rop = rhs->tp->nb_gt;
    break;
  case LQ:
    op = lhs->tp->nb_le;
    rop = rhs->tp->nb_le;
    break;
  case GQ:
    op = lhs->tp->nb_ge;
    rop = rhs->tp->nb_ge;
    break;
  case EQ:
    op = lhs->tp->nb_eq;
    rop = rhs->tp->nb_eq;
    break;
  case NEQ:
    op = lhs->tp->nb_nq;
    rop = rhs->tp->nb_nq;
    break;
  case AND:
    op = lhs->tp->nb_and;
    rop = rhs->tp->nb_and;
    break;
  case OR:
    op = lhs->tp->nb_or;
    rop = rhs->tp->nb_or;
    break;
  default:
    break;
  }

  if (op) {
    VPtr r = op(lhs, rhs);
    if (r != NotImplemented) {
      m_Stack.push(r);
      return;
    }
  }
  if (rop) {
    VPtr r = rop(rhs, lhs);
    if (r != NotImplemented) {
      m_Stack.push(r);
      return;
    }
  }

	auto caller = m_FrameStack.back();
	auto locations = caller->code_object->source_map.at(caller->instruction_pointer);
	throw Diagnostic::Error(
			DiagnosticCode::InvalidBinary, 
			"Unhandled binary operator {} between operands of type {} and {}.",
			binary_op_to_string(compare_type), lhs->tp->name, rhs->tp->name)
		.Label(locations[0], "Unsupported binary operation")
		.Label(locations[1], "Operand of type {}", lhs->tp->name)
		.Label(locations[2], "Operand of type {}", rhs->tp->name);
}

// If builtin => build a dict and an array
// Else       => directly pop arguments from stack into locals
// So this function has to accept an amount of args\kwargs that are on the stack
// And then basically decide to push them to dict\array or directly into locals
void ByteCodeVM::InvokeFunction(const VPtr &callable,
                                std::size_t positional_count,
                                std::size_t keyword_count) {
	const auto caller = m_FrameStack.back();

  m_FrameStack.push_back(std::make_shared<Frame>());
  auto &call_frame = *m_FrameStack.back();

  // If builtin or constructor we create array + dict
  if (callable->tp == BuiltinFunctionTypeObject ||
      (callable->tp->nb_call && callable->tp != FunctionTypeObject)) {
    auto dict = mk_dict();
    auto arr = mk_arr(std::vector<VPtr>{});

    for (std::size_t i = 0; i < keyword_count; i++) {
      const auto kname = m_Stack.top();
      m_Stack.pop();
      const auto kval = m_Stack.top();
      m_Stack.pop();
      dict->OperatorIndexSet(kname, kval);
    }
    for (std::size_t i = 0; i < positional_count; i++) {
      arr->value.push_back(m_Stack.top());
      m_Stack.pop();
    }

    std::reverse(arr->value.begin(), arr->value.end());
    m_Stack.push(arr);
    m_Stack.push(dict);

    callable->tp->nb_call(*this, callable);

    m_FrameStack.pop_back();
    return;
  }

  const auto fn = dynamic_cast<FunctionValue *>(callable.get());
  if (!fn) {
		auto call_location = caller->code_object->source_map.at(caller->instruction_pointer)[0];
		throw Diagnostic::Error(DiagnosticCode::NotCallable, "Object of type {} is not callable.", callable->tp->name)
			.Label(call_location, "Not callable");
  }
  auto code_object = fn->code_object;

  call_frame.globals = fn->globals;
  call_frame.locals_index = m_Locals.size();
  call_frame.locals_amount = code_object->locals.size();

  for (const auto &local_name : code_object->locals) {
    m_Locals.push_back(std::make_shared<Variable>(
        true,
        VALUE_TYPE::UNDEFINED,
        mk_undefined(),
        call_frame.globals && call_frame.globals->code_object
            ? call_frame.globals->code_object->name
            : "__main__",
        local_name,
        true));
  }

	const Parameter *args = nullptr, *kwargs = nullptr;
  for (const auto &parameter : code_object->params) {
		if (parameter.kind == ParamKind::Args)   args = &parameter;
		if (parameter.kind == ParamKind::Kwargs) kwargs = &parameter;
	}


  // Here we need three iterations
  // 1. key-word args
  // 2. positional args
  // 3. check if any params weren't passed. Use default if available, else throw
  // an error

	std::size_t remaining_pos = 0;
  for (std::size_t i = 0; i < keyword_count; i++) {
    const auto kname = m_Stack.top();
    m_Stack.pop();
    const auto kval = m_Stack.top();
    m_Stack.pop();

		// FIXME: Using FindInFrame here is wrong, since it searchs for locals as well.
		// Search only in params.
    auto variable = FindInFrame(call_frame,
                                static_cast<StringValue *>(kname.get())->value,
                                m_Locals);

		if (!variable) { 
			if (kwargs) {
				auto &variable = m_Locals[call_frame.locals_index + kwargs->local_index];

				// if not initialized, initialize
				variable->value = variable->type == VALUE_TYPE::DICT ? variable->value : mk_dict();
				variable->type = variable->value->type;
				variable->is_tdz = false;

				variable->value->OperatorIndexSet(kname, kval);
			} else {
				// TODO: maybe we just implicitly fill kwargs anyways? Figure it out later.
				throw std::runtime_error("Too many keyword arguments");
			}
			continue;
		}

    variable->value = kval;
    variable->type = kval->type;
    variable->is_tdz = false;
  }


  const auto &params = code_object->params;

  // Находим конец первых positional_count позиционных параметров.
  std::size_t end = 0;
  std::size_t found = 0;

  while (end < params.size() && found < positional_count) {
    if (params[end].kind == ParamKind::PositionalOrKeyword)
      ++found;
    ++end;
  }
	remaining_pos = positional_count - found;

	// fn foo(a, b, *args, =d, c) {}
	// foo(1, 2, 3, 4, d=5, 6)
	//	
	// end = 5
	// found = 3
	// 
	// so we need to fill args FIRSTLY(!!!) with the two remaining params,
	// and only then fill the actual positional args
	

	// Fill args and kwargs with the rest
	if (args) {
    auto &variable = m_Locals[call_frame.locals_index + args->local_index];
		std::vector<VPtr> values;

		for (int i = 0; i < remaining_pos; i++) {
			values.push_back(m_Stack.top());
			m_Stack.pop();
		}
		std::ranges::reverse(values);

		variable->value = mk_arr(std::move(values));
    variable->type = variable->value->type;
    variable->is_tdz = false;
	} else {
		if (found != positional_count) {
			auto call_location = caller->code_object->source_map.at(caller->instruction_pointer)[0];
			auto def_location = fn->code_object->declaration_location;
			throw Diagnostic::Error(DiagnosticCode::TooManyArguments, "Too many positional arguments")
				.Label(call_location, "{} arguments provided", positional_count)
				.Label(def_location, "Expected {} arguments", found);
		}
	}

	

  // Заполняем именно эти параметры в обратном порядке.
  while (end > 0) {
    const auto &parameter = params[--end];

    if (parameter.kind != ParamKind::PositionalOrKeyword) continue;

    auto &variable = m_Locals[call_frame.locals_index + parameter.local_index];

    if (!variable->is_tdz)
      throw std::runtime_error(std::format("ERROR [MULTIPLE_ARGS]: Multiple values for argument '{}'", parameter.name));

    variable->value = std::move(m_Stack.top());
    m_Stack.pop();

    variable->type = variable->value->type;
    variable->is_tdz = false;
  }

  for (const auto &parameter : code_object->params) {
    auto &variable = m_Locals[call_frame.locals_index + parameter.local_index];
    if (variable->type != VALUE_TYPE::UNDEFINED) continue;
    if (parameter.has_default) {
      const auto value = code_object->constants[parameter.default_const_index];
      variable->value = value;
      variable->type = value->type;
    } else if (parameter.kind != ParamKind::Args && parameter.kind != ParamKind::Kwargs)
      throw std::runtime_error(std::format("ERROR [MISSING_ARGS]: Missing required argument '{}'", parameter.name));
  }


  call_frame.code_object = code_object;
  callable->tp->nb_call(*this, callable);

  m_Locals.resize(call_frame.locals_index);
  m_FrameStack.pop_back();
}

void ByteCodeVM::LoadModule(const std::string &module_name) {
  Module module{base_path, module_name};
  if (module.IsCacheValid()) {
    module.DeserializeCache();
  } else {
    module.Tokenize();
    module.Parse();
    const auto result = module.Resolve();

    // ThrowIfHasDiagnosticErrors(module_name,
    //                            result->diagnostics,
    //                            module.GetLines());
    module.Generate();
    // module.SerializeCache();
  }

  auto module_frame = module.Run(*this, modules["__builtins__"]);

  modules[module.name] = module_frame;

  const auto frame_value = mk_module(module_frame);
  m_Stack.push(frame_value);
}

} // namespace yapl
