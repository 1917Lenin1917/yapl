//
// Created by Максим Литвиненко on 27.08.2025.
//

#include <ranges>

#include "yapl/ByteCodeVisitor.hpp"
#include "yapl/ByteCode.hpp"
#include "yapl/CodeObject.hpp"
#include "yapl/values/CodeObjectValue.hpp"
#include "yapl/values/IntegerValue.hpp"

#include "yapl/ASTNode.hpp"

namespace yapl {

// 1 + 2
// LOAD_CONST 0
// LOAD_CONST 1
// BIN_OP 0

// 1. visit_BinaryOp (1 + 2)
// 1.1. visit_Literal (1)
// 1.1.1. check if 1 exists in constants, if not, push it
// 1.1.2. add LOAD_CONST {idx} to opcode of current object
// 1.2. visit_Literal (2)
// 1.2.1. check if 2 exists in constants, if not, push it
// 1.2.2. add LOAD_CONST {idx} to opcode of current object
// 1.2. add BIN_OP 0 to opcode of current object

std::shared_ptr<CodeObject> ByteCodeVisitor::visit_RootASTNode(const RootASTNode &node)
{
  m_ObjectStack.push_back(std::make_shared<CodeObject>(CodeObject{ .name = "__main__" }));
  m_CompileContextStack.push_back({
    .resolution_result = m_ResolutionResult,
    .co = m_ObjectStack.back(),
  });

  for (const auto& child_node : node.nodes)
  {
    child_node->visit(*this);
  }
  m_CompileContextStack.pop_back();
	Emit({node.range}, HALT);

  return m_ObjectStack.back();
}

void ByteCodeVisitor::visit(const VariableASTNode &node)
{
  const auto current_object = m_ObjectStack.back();

  const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(node.id);
  const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);
  const std::size_t locals_idx = m_CompileContextStack.back().AllocateLocal(symbol_id, symbol.name);

  if (node.value) node.value->visit(*this);
  else            Emit({node.range}, LOAD_UNDEF); 

	Emit({node.range}, INIT_VAR, {locals_idx});
}

void ByteCodeVisitor::visit(const UnaryOpASTNode &node)
{
  const auto current_object = m_ObjectStack.back();

  node.RHS->visit(*this);

	UnaryOp op;
  switch (node.op.type)
  {
    case TOKEN_TYPE::PLUS:  op = POS; break;
    case TOKEN_TYPE::MINUS: op = NEG; break;
    case TOKEN_TYPE::NOT:   op = NOT; break;
    default: throw std::runtime_error("Unhandled token");
  }
	Emit({node.range}, UNARY_OP, {op});
}

void ByteCodeVisitor::visit(const BinaryOpASTNode &node)
{
  const auto current_object = m_ObjectStack.back();

  node.LHS->visit(*this);
  node.RHS->visit(*this);

	BinaryOp op;
  switch (node.op.type) {
    case TOKEN_TYPE::PLUS:  op = ADD; break;
    case TOKEN_TYPE::TIMES: op = MUL; break;
    case TOKEN_TYPE::MINUS: op = SUB; break;
    case TOKEN_TYPE::SLASH: op = DIV; break;
    case TOKEN_TYPE::MOD:   op = MOD; break;
    case TOKEN_TYPE::LT:    op = LT;  break;
    case TOKEN_TYPE::GT:    op = GT;  break;
    case TOKEN_TYPE::LQ:    op = LQ;  break;
    case TOKEN_TYPE::GQ:    op = GQ;  break;
    case TOKEN_TYPE::EQ:    op = EQ;  break;
    case TOKEN_TYPE::NEQ:   op = NEQ; break;
    case TOKEN_TYPE::AND:   op = AND; break;
    case TOKEN_TYPE::OR:    op = OR;  break;
    default: throw std::runtime_error("Unhandled token");
  }

	Emit({ node.op.range , node.LHS->range, node.RHS->range}, BINARY_OP, {op});
}

void ByteCodeVisitor::visit(const IdentifierASTNode &node)
{
  const auto current_object = m_ObjectStack.back();
  const std::size_t symbol_id = m_ResolutionResult.node_to_symbol.at(node.id);
  const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);
  const auto& scope = m_ResolutionResult.scopes.at(symbol.declaration_scope_id);
  const auto& current_scope = m_ResolutionResult.scopes.at(m_ResolutionResult.node_to_scope.at(node.id));

  if (symbol.is_builtin)
  {
    std::size_t index = m_CompileContextStack.back().GetOrCreateNameIndex(symbol_id, symbol.name);

		Emit({ node.range }, next_identifier_as_store_name ? STORE_BUILTIN : LOAD_BUILTIN, {index});
    next_identifier_as_store_name = false;
    return;
  }
  if (scope.kind == ScopeKind::Module && scope.id != current_scope.id && symbol.kind != SymbolKind::Import)
  {
    bool is_module = false;
    std::size_t parent_scope_id = current_scope.parent_scope_id;
    while (parent_scope_id != -1ull)
    {
      auto& parent_scope = m_ResolutionResult.scopes.at(parent_scope_id);
      if (parent_scope.kind == ScopeKind::Function)
      {
        is_module = true;
        break;
      }

      parent_scope_id = parent_scope.parent_scope_id;
    }
    if (is_module)
    {
      std::size_t index = m_CompileContextStack.at(0).GetLocalIndex(symbol_id);

			Emit({ node.range }, next_identifier_as_store_name ? STORE_GLOBAL : LOAD_GLOBAL, {index});
      next_identifier_as_store_name = false;
      return;
    }
  }
  if (symbol.IsLocal())
  {
    std::size_t index = m_CompileContextStack.back().GetLocalIndex(symbol_id);

		Emit({ node.range }, next_identifier_as_store_name ? STORE_LOCAL : LOAD_LOCAL, {index});
    next_identifier_as_store_name = false;
    return;
  }
  std::size_t index = m_CompileContextStack.back().GetOrCreateNameIndex(symbol_id, symbol.name);

	Emit({ node.range }, next_identifier_as_store_name ? STORE_NAME : LOAD_NAME, {index});
  next_identifier_as_store_name = false;
}

void ByteCodeVisitor::visit(const IntegerASTNode &node)
{
  emitConstantForNode<int, IntegerValue>(node.value, node.range);
}

void ByteCodeVisitor::visit(const FloatASTNode &node)
{
  emitConstantForNode<float, FloatValue>(node.value, node.range);
}

void ByteCodeVisitor::visit(const BooleanASTNode &node)
{
  emitConstantForNode<bool, BooleanValue>(node.value, node.range);
}

void ByteCodeVisitor::visit(const StringASTNode &node)
{
  emitConstantForNode<std::string, StringValue>(node.value, node.range);
}

void ByteCodeVisitor::visit(const ArrayASTNode &node)
{
  for (const auto& value : std::ranges::reverse_view(node.values))
    value->visit(*this);

  const auto current_object = m_ObjectStack.back();
	Emit({ node.range }, MAKE_ARR, {node.values.size()});
}

void ByteCodeVisitor::visit(const DictASTNode &node)
{
  std::size_t len = node.keys.size();

  for (std::size_t i = 0; i < len; i++)
  {
    node.keys[i]->visit(*this);
    node.values[i]->visit(*this);
  }

  const auto current_object = m_ObjectStack.back();
	Emit({ node.range }, MAKE_DICT, {len});
}

void ByteCodeVisitor::visit(const IfElseExpressionASTNode &node)
{
  auto current_object = m_ObjectStack.back();

  node.condition->visit(*this);

  const std::size_t jmp_if_false_operand_idx = Emit({ node.range }, JMP_IF_FALSE, {0}) + 1;

  node.true_scope->visit(*this);

  if (node.false_scope)
  {
    const std::size_t jmp_operand_idx = Emit({ node.range }, JMP, {0}) + 1;

    const std::size_t else_start_ip = current_object->op_codes.size();
    current_object->op_codes[jmp_if_false_operand_idx] =
      static_cast<OpCode>(else_start_ip - (jmp_if_false_operand_idx + 1));

    node.false_scope->visit(*this);

    const std::size_t end_ip = current_object->op_codes.size();
    current_object->op_codes[jmp_operand_idx] =
      static_cast<OpCode>(end_ip - (jmp_operand_idx + 1));
  }
  else
  {
    const std::size_t end_ip = current_object->op_codes.size();
    current_object->op_codes[jmp_if_false_operand_idx] =
      static_cast<OpCode>(end_ip - (jmp_if_false_operand_idx + 1));
  }
}

void ByteCodeVisitor::visit(const ScopeASTNode &node)
{
  const auto current_object = m_ObjectStack.back();

  for (const auto& child_node : node.nodes)
    child_node->visit(*this);
  for (std::size_t idx = 0; idx < current_object->locals.size(); idx++)
		Emit({ node.range }, DEINIT_VAR, {idx}); // TODO: this probably shoudn't be node.range, just the last line?
}

void ByteCodeVisitor::visit(const ForLoopASTNode &node)
{
  const auto current_object = m_ObjectStack.back();
  // m_CompileContextStack.push_back({
  //   .resolution_result = m_ResolutionResult,
  //   .co = m_ObjectStack.back(),
  // });

  node.declaration->visit(*this);

  const std::size_t cond_start = current_object->op_codes.size();
  node.condition->visit(*this);

  const size_t jmp_out_len_idx = Emit({node.condition->range}, JMP_IF_FALSE, {0}) + 1; 

  node.scope->visit(*this);
  node.increment->visit(*this);

  // 6) jump back to condition start (node_value)
  const std::size_t jmp_back_len_idx = Emit({node.condition->range}, JMP, {0}) + 1;

  // Patch backward jump:
  // immediate = target_index - (len_idx + 1)  ==> jump from after-immediate to cond_start
  const int back = static_cast<int>(cond_start) - static_cast<int>(jmp_back_len_idx + 1);
  current_object->op_codes[jmp_back_len_idx] = static_cast<OpCode>(back);

  // Patch "exit the loop" forward jump:
  // immediate = end_index - (len_idx + 1)  ==> jump from after-immediate to after-loop
  const int out = static_cast<int>(current_object->op_codes.size()) - static_cast<int>(jmp_out_len_idx + 1);
  current_object->op_codes[jmp_out_len_idx] = static_cast<OpCode>(out);

  // m_CompileContextStack.pop_back();
}

void ByteCodeVisitor::visit(const ForEachLoopASTNode &node)
{
  const auto current_object = m_ObjectStack.back();
  // const std::size_t symbol_id = m_ResolutionResult.node_to_symbol.at(node.id);
  // const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);

  // m_CompileContextStack.push_back({
  //   .resolution_result = m_ResolutionResult,
  //   .co = m_ObjectStack.back(),
  // });

  // std::size_t index = m_CompileContextStack.back().AllocateLocal(symbol_id, symbol.name);
  m_CompileContextStack.back().co->locals.push_back(node.identifier.value);
  std::size_t index = m_CompileContextStack.back().co->locals.size() - 1;

	Emit({node.identifier.range}, LOAD_UNDEF);
	Emit({node.identifier.range}, INIT_VAR, {index});

  node.iterable_expr->visit(*this);
	Emit({node.iterable_expr->range}, GET_ITER);

	std::size_t idx = Emit({node.iterable_expr->range}, FOR_ITER, {0}) + 1;

	Emit({node.identifier.range}, STORE_LOCAL, {index});

  node.scope->visit(*this);

  current_object->op_codes.at(idx) = static_cast<OpCode>(current_object->op_codes.size() - idx + 1);

	Emit({ node.range }, JMP, {idx - current_object->op_codes.size() - 3});
  // m_CompileContextStack.pop_back();
}

void ByteCodeVisitor::visit(const WhileLoopASTNode &node)
{
  const auto current_object = m_ObjectStack.back();

  const std::size_t cond_start = current_object->op_codes.size();

  node.condition->visit(*this);
  std::size_t jmp_out_len_idx = Emit({node.condition->range}, JMP_IF_FALSE, {0}) + 1; 

  node.scope->visit(*this);
  std::size_t jmp_back_len_idx = Emit({node.condition->range}, JMP, {0}) + 1; 

  const std::size_t back = cond_start - jmp_back_len_idx - 1;
  current_object->op_codes[jmp_back_len_idx] = static_cast<OpCode>(back);

  const std::size_t out = current_object->op_codes.size() - jmp_out_len_idx -1;
  current_object->op_codes[jmp_out_len_idx] = static_cast<OpCode>(out);
}

void ByteCodeVisitor::visit(const StatementASTNode &node)
{
  // for now just handle assignment to variable statement
  // TODO: handle method and property assignment

  // push rhs to stack
  node.RHS->visit(*this);

  next_identifier_as_store_name = true;

  node.base->visit(*this);
}

void ByteCodeVisitor::visit(const FunctionASTNode &node)
{
  const auto current_object = m_ObjectStack.back();
  const std::size_t symbol_id = m_ResolutionResult.node_to_symbol.at(node.id);
  const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);

	m_ObjectStack.push_back(std::make_shared<CodeObject>(CodeObject{
		.module = false,
		.name = symbol.name,
		.declaration_location = {
			.file_id = m_ResolutionResult.file_id,
			.range = node.decl->range,
		},
	}));
  m_CompileContextStack.push_back({
    .resolution_result = m_ResolutionResult,
    .co = m_ObjectStack.back(),
  });

  node.decl->visit(*this);
  node.body->visit(*this);

  auto f_code_object = m_ObjectStack.back();
  m_ObjectStack.pop_back();
	m_CompileContextStack.pop_back();

  current_object->constants.push_back(std::make_shared<CodeObjectValue>(f_code_object));
  const std::size_t idx = current_object->constants.size() - 1;

  m_CompileContextStack.back().GetOrCreateNameIndex(symbol_id, symbol.name);

	Emit({ node.range }, LOAD_CONST, {idx});
	Emit({ node.range }, MAKE_FUNC);
}

void ByteCodeVisitor::visit(const FunctionDeclASTNode &node)
{
  node.args->visit(*this);
}

void ByteCodeVisitor::visit(const ReturnStatementASTNode &node)
{
  node.expr->visit(*this);

  auto& current_object = m_ObjectStack.back();
	Emit({ node.range }, RETURN);
}

void ByteCodeVisitor::visit(const FunctionCallASTNode &node)
{
  // Firstly, visit all regular params, then key-params
  std::size_t pos_args = 0, kw_args = 0;
  for (const auto& arg : node.args)
  {
    if (dynamic_cast<KeyParamExpressionASTNode*>(arg.get())) continue;
    arg->visit(*this);
    pos_args += 1;
  }
  for (const auto& arg : node.args)
  {
    if (!dynamic_cast<KeyParamExpressionASTNode*>(arg.get())) continue;
    arg->visit(*this);
    kw_args += 1;
  }

  node.base->visit(*this);

  const auto current_object = m_ObjectStack.back();

  if (kw_args) Emit({ node.range }, KW_CALL, {pos_args, kw_args});
  else 			   Emit({ node.range }, CALL, {pos_args});
}

void ByteCodeVisitor::visit(const FunctionArgumentListASTNode &node)
{
  const auto current_object = m_ObjectStack.back();

  for (const auto& arg : node.args)
  {
    const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(arg->id);
    const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);
    const std::size_t idx = m_CompileContextStack.back().AllocateLocal(symbol_id, symbol.name);

    auto kind = ParamKind::PositionalOrKeyword;
		// if (arg->is_args)    kind = ParamKind::Args;
		// if (arg->is_kwargs)  kind = ParamKind::Kwargs;
		if (arg->is_keyword) kind = ParamKind::KeywordOnly;

    m_CompileContextStack.back().CreateParameter(Parameter{
      .name        = symbol.name,
      .kind        = kind,
      .local_index = idx
    });
  }

	if (node.args_arg) {
    const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(node.args_arg->id);
    const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);
    const std::size_t idx = m_CompileContextStack.back().AllocateLocal(symbol_id, symbol.name);

    m_CompileContextStack.back().CreateParameter(Parameter{
      .name        = symbol.name,
      .kind        = ParamKind::Args,
      .local_index = idx
    });
	}

	if (node.kwargs_arg) {
    const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(node.kwargs_arg->id);
    const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);
    const std::size_t idx = m_CompileContextStack.back().AllocateLocal(symbol_id, symbol.name);

    m_CompileContextStack.back().CreateParameter(Parameter{
      .name        = symbol.name,
      .kind        = ParamKind::Kwargs,
      .local_index = idx
    });
	}
}

void ByteCodeVisitor::visit(const MethodCallASTNode &node)
{
  // Firstly, visit all regular params, then key-params
  std::size_t pos_args = 0, kw_args = 0;
  for (const auto& arg : node.args)
  {
    if (dynamic_cast<KeyParamExpressionASTNode*>(arg.get())) continue;
    arg->visit(*this);
    pos_args += 1;
  }
  for (const auto& arg : node.args)
  {
    if (!dynamic_cast<KeyParamExpressionASTNode*>(arg.get())) continue;
    arg->visit(*this);
    kw_args += 1;
  }

  node.base_expr->visit(*this);

  const auto current_object = m_ObjectStack.back();
  // const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(node.id);
  // const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);
  //
  // const std::size_t index = m_CompileContextStack.back().GetOrCreateNameIndex(symbol_id, symbol.name);
  m_CompileContextStack.back().co->names.push_back(node.name.value);
  const std::size_t index = m_CompileContextStack.back().co->names.size() - 1;

  if (kw_args) Emit({ node.range }, KW_CALL_METHOD, {index, pos_args, kw_args});
  else         Emit({ node.range }, CALL_METHOD, {index, pos_args});
}

void ByteCodeVisitor::visit(const GetPropertyASTNode &node)
{
  node.base_expr->visit(*this);

  const auto current_object = m_ObjectStack.back();
  m_CompileContextStack.back().co->names.push_back(node.name.value);
  const std::size_t index = m_CompileContextStack.back().co->names.size() - 1;

	Emit({ node.range }, GET_PROPERTY, {index});
}

void ByteCodeVisitor::visit(const SetPropertyASTNode &node)
{
  // TODO: Maybe attributes should also be symbols?
  node.RHS->visit(*this);
  node.base_expr->visit(*this);

  const auto current_object = m_ObjectStack.back();
  // const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(node.id);
  // const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);

  // const std::size_t index = m_CompileContextStack.back().GetOrCreateNameIndex(symbol_id, symbol.name);
  m_CompileContextStack.back().co->names.push_back(node.name.value);
  std::size_t index = m_CompileContextStack.back().co->names.size() - 1;

	Emit({ node.range }, SET_PROPERTY, {index});
}

void ByteCodeVisitor::visit(const ClassASTNode &node)
{
  const auto current_object = m_ObjectStack.back();

  for (const auto& _method_node : node.member_functions)
  {
    // const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(_method_node->id);
    // const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);

    const auto method_node = static_cast<FunctionASTNode*>(_method_node.get());
    const auto decl_node = static_cast<FunctionDeclASTNode*>(method_node->decl.get());

    m_ObjectStack.push_back(std::make_shared<CodeObject>(CodeObject{ .name = decl_node->name.value }));
    m_CompileContextStack.push_back({
      .resolution_result = m_ResolutionResult,
      .co = m_ObjectStack.back(),
    });

    method_node->decl->visit(*this);
    method_node->body->visit(*this);

    m_CompileContextStack.pop_back();
    const auto method_code_object = m_ObjectStack.back();
    m_ObjectStack.pop_back();

    current_object->constants.push_back(mk_code_obj(method_code_object));
    const std::size_t code_idx = current_object->constants.size() - 1;

		Emit({_method_node->range}, LOAD_CONST, {code_idx});
    emitConstantForNode<std::string, StringValue>(decl_node->name.value, decl_node->range);
  }

  const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(node.id);
  const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);

  const std::size_t name_index = m_CompileContextStack.back().GetOrCreateNameIndex(symbol_id, symbol.name);

	Emit({ node.range }, MAKE_TYPE, {name_index, node.member_functions.size()});
}

void ByteCodeVisitor::visit(const ExportASTNode &node)
{
  const auto current_object = m_ObjectStack.back();

  for (const auto& var : node.variables)
  {
    const auto& symbol_id = m_ResolutionResult.node_to_symbol.at(var->id);
    const auto& symbol = m_ResolutionResult.symbols.at(symbol_id);

    const std::size_t index = symbol.IsLocal() ?
			 m_CompileContextStack.back().GetLocalIndex(symbol_id) :
			 m_CompileContextStack.back().GetOrCreateNameIndex(symbol_id, symbol.name);

    current_object->exports.push_back((Export{
      .kind = symbol.IsLocal() ? ExportKind::LOCAL : ExportKind::NAME,
      .index = index,
      .name = symbol.name,
    }));
  }
}

void ByteCodeVisitor::visit(const ImportASTNode &node)
{
  const auto current_object = m_ObjectStack.back();
  const std::size_t scope_id = m_ResolutionResult.node_to_scope.at(node.id);
  const auto& scope = m_ResolutionResult.scopes.at(scope_id);

  node.module->visit(*this);

	Emit({ node.range }, LOAD_MODULE);

  for (const auto& identifier : node.identifiers)
  {
    const std::size_t symbol_id = scope.name_to_symbol.at(identifier.value);
    const std::size_t index = m_CompileContextStack.back().GetOrCreateNameIndex(symbol_id, identifier.value);

		Emit({identifier.range}, IMPORT_NAME, {index});
  }

	Emit({ node.range }, POP);
}

void ByteCodeVisitor::visit(const IndexASTNode &node)
{
  node.base_expr->visit(*this);
  node.index_expr->visit(*this);

  const auto current_object = m_ObjectStack.back();

  if (m_IsSetIndex)
  {
    m_IsSetIndex = false;
    return;
  }

	Emit({ node.range }, GET_INDEX);
}

void ByteCodeVisitor::visit(const StatementIndexASTNode &node)
{
  m_IsSetIndex = true;
  node.identifier->visit(*this);
  node.RHS->visit(*this);

	Emit({ node.range }, SET_INDEX);
}

void ByteCodeVisitor::visit(const KeyParamExpressionASTNode &node)
{
  node.expression->visit(*this);
  emitConstantForNode<std::string, StringValue>(node.identifier.value, node.identifier.range);
}

}
