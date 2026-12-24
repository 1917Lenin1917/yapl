#include <format>
#include <string_view>
#include <ranges>

#include "yapl/Resolver.hpp"

#include "yapl/values/ArrayValue.hpp"
#include "yapl/values/DictValue.hpp"
#include "yapl/values/FunctionValue.hpp"
#include "yapl/values/IntegerValue.hpp"
#include "yapl/values/TypeObjectValue.hpp"

namespace yapl {

Symbol::operator JSON() const {
  return {
		{"id"                  , this->id},
		{"name"                , this->name},
		{"kind"                , to_string(this->kind)},
		{"is_exported"         , this->is_exported},
		{"is_builtin"          , this->is_builtin},
		{"declaration_scope_id", this->declaration_scope_id},
		{"declaration_node_id" , this->declaration_node_id},
		{"owned_scope_id"      , this->owned_scope_id},
		{"is_local"            , this->IsLocal()},
  };
}

Scope::operator JSON() const {
	return {
		{"id", this->id},
		{"kind", to_string(this->kind)},
		{"parent_scope_id", this->parent_scope_id},
		{"owner_symbol_id", this->owner_symbol_id},
		{"node_id", this->node_id},
		{"declared_symbols", this->declared_symbols},
		{"name_to_symbol", this->name_to_symbol}
	};
}

ResolutionResult::operator JSON() const {
  return {
		{"version", this->version},
		{"file_id", this->file_id},
		{"diagnostics", diagnostics},
		{"symbols", symbols},
		{"scopes", scopes},
  };
}

ResolutionResult Resolver::Resolve(const RootASTNode &ast_node) {
  m_Result = {};
  m_ScopeStack.clear();
  m_ScopeId = 0;
  m_SymbolId = 0;

  const std::size_t module_scope_id =
      PushScope(ScopeKind::Module, ast_node.id, -1ull);

  BindNodeToScope(ast_node.id, module_scope_id);

  SeedBuiltins();

  for (const auto &child_node : ast_node.nodes) {
    child_node->visit(*this);
  }

  PopScope();

  return std::move(m_Result);
}

void Resolver::visit(const VariableASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  if (node.value != nullptr) {
    node.value->visit(*this);
  }

  auto &scope = CurrentScope();

  const auto iterator = scope.name_to_symbol.find(node.name.value);
  if (iterator != scope.name_to_symbol.end()) {
    const auto &previous_symbol = m_Result.symbols[iterator->second];
    ReportDuplicateDeclaration(node.name, previous_symbol);
    return;
  }

  if (const auto shadowed_symbol_id = LookupInParentScopes(node.name.value);
      shadowed_symbol_id != -1ull) {
    ReportShadowingDeclaration(node.name, m_Result.symbols[shadowed_symbol_id]);
  }

  const std::size_t symbol_id = m_SymbolId++;

  const auto symbol_kind = node.type.type == TOKEN_TYPE::CONST
                               ? SymbolKind::Constant
                               : SymbolKind::Mutable;

  m_Result.symbols.push_back(Symbol{
      .id = symbol_id,
      .name = node.name.value,
      .kind = symbol_kind,
      .is_exported = false,
      .declaration_scope_id = scope.id,
      .declaration_node_id = node.id,
      .declaration_location = ToLocation(node.name),
      .reference_locations = {},
      .reference_node_ids = {},
  });

  scope.name_to_symbol.emplace(node.name.value, symbol_id);
  scope.declared_symbols.push_back(symbol_id);

  BindNodeToSymbol(node.id, symbol_id);
}

void Resolver::visit(const UnaryOpASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
  node.RHS->visit(*this);
}

void Resolver::visit(const BinaryOpASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
  node.LHS->visit(*this);
  node.RHS->visit(*this);
}

void Resolver::visit(const IdentifierASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  const std::size_t symbol_id = LookupInCurrentOrParentScopes(node.token.value);
  if (symbol_id == -1ull) {
    ReportUnknownIdentifier(node.token);
    return;
  }

  auto &symbol = m_Result.symbols[symbol_id];

  BindNodeToSymbol(node.id, symbol_id);

  symbol.reference_node_ids.push_back(node.id);
  symbol.reference_locations.push_back(ToLocation(node));

  m_Result.symbol_references.push_back(SymbolReference{
      .node_id = node.id,
      .symbol_id = symbol_id,
      .scope_id = CurrentScopeId(),
      .location = ToLocation(node),
      .kind = ReferenceKind::Read,
  });
}

void Resolver::visit(const IntegerASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
}

void Resolver::visit(const FloatASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
}

void Resolver::visit(const BooleanASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
}

void Resolver::visit(const StringASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
}

void Resolver::visit(const ArrayASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  for (const auto &value : node.values)
    value->visit(*this);
}

void Resolver::visit(const DictASTNode &node) {}

void Resolver::visit(const IfElseExpressionASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  node.condition->visit(*this);

  const std::size_t parent_scope_id = CurrentScopeId();

  const std::size_t true_scope_id =
      PushScope(ScopeKind::Block, node.true_scope->id, parent_scope_id);
  BindNodeToScope(node.true_scope->id, true_scope_id);
  node.true_scope->visit(*this);
  PopScope();

  if (node.false_scope != nullptr) {
    const std::size_t false_scope_id =
        PushScope(ScopeKind::Block, node.false_scope->id, parent_scope_id);
    BindNodeToScope(node.false_scope->id, false_scope_id);
    node.false_scope->visit(*this);
    PopScope();
  }
}

void Resolver::visit(const ScopeASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
  for (const auto &child_node : node.nodes) {
    child_node->visit(*this);
  }
}

void Resolver::visit(const ForLoopASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  const std::size_t parent_scope_id = CurrentScopeId();

  const std::size_t loop_scope_id =
      PushScope(ScopeKind::Block, node.id, parent_scope_id);

  node.declaration->visit(*this);
  node.condition->visit(*this);
  node.increment->visit(*this);

  BindNodeToScope(node.scope->id, loop_scope_id);
  node.scope->visit(*this);

  PopScope();
}

void Resolver::visit(const ForEachLoopASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  const std::size_t parent_scope_id = CurrentScopeId();

  if (node.iterable_expr != nullptr) {
    node.iterable_expr->visit(*this);
  }

  const std::size_t loop_scope_id =
      PushScope(ScopeKind::Block, node.id, parent_scope_id);

  auto &scope = CurrentScope();

  const auto duplicate_iterator =
      scope.name_to_symbol.find(node.identifier.value);
  if (duplicate_iterator != scope.name_to_symbol.end()) {
    const auto &previous_symbol = m_Result.symbols[duplicate_iterator->second];
    ReportDuplicateDeclaration(node.identifier, previous_symbol);
  } else {
    const std::size_t shadowed_symbol_id =
        LookupInParentScopes(node.identifier.value);
    if (shadowed_symbol_id != -1ull) {
      ReportShadowingDeclaration(node.identifier,
                                 m_Result.symbols[shadowed_symbol_id]);
    }

    const std::size_t symbol_id = m_SymbolId++;

    m_Result.symbols.push_back(Symbol{
        .id = symbol_id,
        .name = node.identifier.value,
        .kind = SymbolKind::Mutable,
        .is_exported = false,
        .declaration_scope_id = scope.id,
        .declaration_node_id = node.id,
        .declaration_location = ToLocation(node.identifier),
        .reference_locations = {},
        .reference_node_ids = {},
    });

    scope.name_to_symbol.emplace(node.identifier.value, symbol_id);
    scope.declared_symbols.push_back(symbol_id);
  }

  BindNodeToScope(node.scope->id, loop_scope_id);
  node.scope->visit(*this);

  PopScope();
}

void Resolver::visit(const WhileLoopASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  node.condition->visit(*this);

  const std::size_t parent_scope_id = CurrentScopeId();

  const std::size_t loop_scope_id =
      PushScope(ScopeKind::Block, node.id, parent_scope_id);

  BindNodeToScope(node.scope->id, loop_scope_id);
  node.scope->visit(*this);

  PopScope();
}

void Resolver::visit(const StatementASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  const auto *identifier_node =
      static_cast<IdentifierASTNode *>(node.base.get());
  ResolveAssignmentTarget(*identifier_node);

  if (node.RHS != nullptr) {
    node.RHS->visit(*this);
  }
}

void Resolver::visit(const FunctionASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  const auto *function_decl =
      static_cast<const FunctionDeclASTNode *>(node.decl.get());

  BindNodeToScope(function_decl->id, CurrentScopeId());

  const std::size_t parent_scope_id = CurrentScopeId();
  auto &parent_scope = CurrentScope();

  const auto duplicate_iterator =
      parent_scope.name_to_symbol.find(function_decl->name.value);
  if (duplicate_iterator != parent_scope.name_to_symbol.end()) {
    const auto &previous_symbol = m_Result.symbols[duplicate_iterator->second];
    ReportDuplicateDeclaration(function_decl->name, previous_symbol);
    return;
  }

  const std::size_t shadowed_symbol_id =
      LookupInParentScopes(function_decl->name.value);
  if (shadowed_symbol_id != -1ull) {
    ReportShadowingDeclaration(function_decl->name,
                               m_Result.symbols[shadowed_symbol_id]);
  }

  // TODO: for now methods shouldn't be symbols, since they can only be called
  // like this.print(), so this messes up global name resolution for builtins
  // for example
  if (CurrentScope().kind != ScopeKind::Class) {
    const std::size_t function_symbol_id = m_SymbolId++;

    m_Result.symbols.push_back({
        .id = function_symbol_id,
        .name = function_decl->name.value,
        .kind = SymbolKind::Function,
        .is_exported = false,
        .declaration_scope_id = parent_scope.id,
        .declaration_node_id = function_decl->id,
        .declaration_location = ToLocation(*function_decl),
        .reference_locations = {},
        .reference_node_ids = {},
    });

    parent_scope.name_to_symbol.emplace(function_decl->name.value,
                                        function_symbol_id);
    parent_scope.declared_symbols.push_back(function_symbol_id);

    BindNodeToSymbol(node.id, function_symbol_id);
    BindNodeToSymbol(function_decl->id, function_symbol_id);
  }

  const std::size_t function_scope_id =
      PushScope(ScopeKind::Function, node.id, parent_scope_id);

  BindNodeToScope(function_decl->args->id, function_scope_id);
  function_decl->args->visit(*this);

  BindNodeToScope(node.body->id, function_scope_id);
  node.body->visit(*this);

  PopScope();
}

void Resolver::visit(const FunctionDeclASTNode &node) {}

void Resolver::visit(const ReturnStatementASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
  node.expr->visit(*this);
}

void Resolver::visit(const FunctionCallASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  if (node.base != nullptr) {
    if (const auto *identifier_node =
            dynamic_cast<const IdentifierASTNode *>(node.base.get())) {
      ResolveCallTarget(*identifier_node);
    } else {
      node.base->visit(*this);
    }
  }

  for (const auto &argument_node : node.args) {
    if (argument_node != nullptr) {
      argument_node->visit(*this);
    }
  }
}

void Resolver::visit(const FunctionArgumentListASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  for (const auto &argument_node : node.args) {
    DeclareFunctionParameter(*argument_node);
  }

  if (node.args_arg != nullptr) {
    DeclareFunctionParameter(*node.args_arg);
  }

  if (node.kwargs_arg != nullptr) {
    DeclareFunctionParameter(*node.kwargs_arg);
  }
}

void Resolver::visit(const MethodCallASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  node.base_expr->visit(*this);

  for (const auto &argument_node : node.args) {
    argument_node->visit(*this);
  }
}

void Resolver::visit(const GetPropertyASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
  node.base_expr->visit(*this);
}

void Resolver::visit(const SetPropertyASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
  node.base_expr->visit(*this);
  node.RHS->visit(*this);
}

void Resolver::visit(const ClassASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  auto &parent_scope = CurrentScope();
  const std::size_t parent_scope_id = CurrentScopeId();

  const auto duplicate_iterator =
      parent_scope.name_to_symbol.find(node.name.value);
  if (duplicate_iterator != parent_scope.name_to_symbol.end()) {
    const auto &previous_symbol = m_Result.symbols[duplicate_iterator->second];
    ReportDuplicateDeclaration(node.name, previous_symbol);
    return;
  }

  const std::size_t shadowed_symbol_id = LookupInParentScopes(node.name.value);
  if (shadowed_symbol_id != -1ull) {
    ReportShadowingDeclaration(node.name, m_Result.symbols[shadowed_symbol_id]);
  }

  const std::size_t class_symbol_id = m_SymbolId++;

  m_Result.symbols.push_back({
      .id = class_symbol_id,
      .name = node.name.value,
      .kind = SymbolKind::Type,
      .is_exported = false,
      .declaration_scope_id = parent_scope.id,
      .declaration_node_id = node.id,
      .declaration_location = ToLocation(node),
      .owned_scope_id = -1ull,
      .reference_locations = {},
      .reference_node_ids = {},
  });

  parent_scope.name_to_symbol.emplace(node.name.value, class_symbol_id);
  parent_scope.declared_symbols.push_back(class_symbol_id);

  BindNodeToSymbol(node.id, class_symbol_id);

  const std::size_t class_scope_id =
      PushScope(ScopeKind::Class, node.id, parent_scope_id);

  m_Result.symbols[class_symbol_id].owned_scope_id = class_scope_id;
  m_Result.scopes[class_scope_id].owner_symbol_id = class_symbol_id;

  for (const auto &member_function_node : node.member_functions) {
    member_function_node->visit(*this);
  }

  PopScope();
}

void Resolver::visit(const ExportASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  if (!EnsureModuleScope(node, "Export", ToLocation(node))) {
    return;
  }

  for (const auto &variable_node : node.variables) {
    const auto *identifier_node =
        static_cast<const IdentifierASTNode *>(variable_node.get());
    ResolveExportTarget(*identifier_node);
  }
}

void Resolver::visit(const ImportASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  if (!EnsureModuleScope(node, "Import", ToLocation(node))) {
    return;
  }

  node.module->visit(*this);

  for (const auto &identifier_token : node.identifiers) {
    DeclareImportedSymbol(identifier_token, node.id);
  }
}

void Resolver::visit(const IndexASTNode &node) {}

void Resolver::visit(const StatementIndexASTNode &node) {}

void Resolver::visit(const KeyParamExpressionASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());
  node.expression->visit(*this);
}

void Resolver::ReportDuplicateDeclaration(const Token &name_token,
                                          const Symbol &prev_symbol) {
  m_Result.diagnostics.emplace_back(
		Diagnostic::Error(DiagnosticCode::DuplicateDeclaration, "Duplicate declaration for {}", name_token.value)
			.Label(ToLocation(name_token), "Redeclared here")
			.Label(prev_symbol.declaration_location, "Previously declared here")
			.Help("Rename one of the declarations")
	);
}

void Resolver::ReportShadowingDeclaration(const Token &name_token,
                                          const Symbol &prev_symbol) {
  m_Result.diagnostics.emplace_back(
		Diagnostic::Warning(DiagnosticCode::ShadowingDeclaration, "Shadowing an outer declaration for {}", name_token.value)
			.Label(ToLocation(name_token), "Redeclared here")
			.Label(prev_symbol.declaration_location, "Previously declared here")
			.Help("Rename one of the declarations")
	);
}

void Resolver::ReportUnknownIdentifier(const Token &name_token) {
	auto diagnostic = 
		Diagnostic::Error(DiagnosticCode::UnknownIdentifier, "Unknown identifier {}", name_token.value)
			.Label(ToLocation(name_token), "Not found in this scope");
	if (auto similar = FindSimilarName(name_token.value))
		diagnostic.Help("Did you mean {}?", similar->name);

	m_Result.diagnostics.emplace_back(std::move(diagnostic));
}

void Resolver::ReportConstReassignment(const Token &name_token) {
	size_t symbol_id = LookupInCurrentOrParentScopes(name_token.value);
	auto& symbol = m_Result.symbols[symbol_id];

  m_Result.diagnostics.emplace_back(
		Diagnostic::Error(DiagnosticCode::ConstReassignment, "Trying to assign to a constant variable {}", name_token.value)
			.Label(ToLocation(name_token), "Reassigning here")
			.Label(symbol.declaration_location, "Declared here")
			.Help("Make variable mutable by changing `const` to `let`.")
	);
}

bool Resolver::EnsureModuleScope(const BaseASTNode &node, const std::string_view construct_name, Location location) {
  if (CurrentScope().kind == ScopeKind::Module) {
    return true;
  }

  m_Result.diagnostics.emplace_back(
		Diagnostic::Error(DiagnosticCode::InvalidModuleScope, "Invalid scope")
			.Label(location, "Invalid statement")
			.Help("Move this statment to the module scope.")
	);

  return false;
}

void Resolver::BindNodeToSymbol(std::size_t node_id, std::size_t symbol_id) {
  m_Result.node_to_symbol[node_id] = symbol_id;
}

void Resolver::BindNodeToScope(std::size_t node_id, std::size_t scope_id) {
  m_Result.node_to_scope[node_id] = scope_id;
}

auto DamLem(std::string_view a, std::string_view b, std::size_t i, std::size_t j) -> std::size_t {
	if (i == 0) return j;
	if (j == 0) return i;

	auto diff = std::min({
		DamLem(a, b, i - 1, j) + 1,
		DamLem(a, b, i, j - 1) + 1,
		DamLem(a, b, i - 1, j - 1) + (a[i - 1] != b[j - 1])
	});

	if (i >= 2 && j >= 2 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1])
		return std::min(diff, DamLem(a, b, i - 2, j - 2) + 1);

	return diff;
}

auto Resolver::FindSimilarName(std::string_view name) -> Symbol* {
	if (name.size() < 3) return nullptr;
	for (auto scope_id : std::ranges::views::reverse(m_ScopeStack)) {
		const auto& scope = m_Result.scopes[scope_id];

		for (auto id : scope.declared_symbols) {
			auto& symbol = m_Result.symbols[id];

			if (DamLem(name, symbol.name, name.size(), symbol.name.size()) < 2)
				return &symbol;
		}
	}

	return nullptr;
}

void Resolver::ResolveAssignmentTarget(const IdentifierASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  const std::size_t symbol_id = LookupInCurrentOrParentScopes(node.token.value);
  if (symbol_id == -1ull) {
    ReportUnknownIdentifier(node.token);
    return;
  }

  auto &symbol = m_Result.symbols[symbol_id];

  if (symbol.kind == SymbolKind::Constant) {
    ReportConstReassignment(node.token);
  }

  BindNodeToSymbol(node.id, symbol_id);

  symbol.reference_node_ids.push_back(node.id);
  symbol.reference_locations.push_back(ToLocation(node));

  m_Result.symbol_references.push_back(SymbolReference{
      .node_id = node.id,
      .symbol_id = symbol_id,
      .scope_id = CurrentScopeId(),
      .location = ToLocation(node),
      .kind = ReferenceKind::Write,
  });
}

void Resolver::ResolveCallTarget(const IdentifierASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  const std::size_t symbol_id = LookupInCurrentOrParentScopes(node.token.value);
  if (symbol_id == -1ull) {
    ReportUnknownIdentifier(node.token);
    return;
  }

  auto &symbol = m_Result.symbols[symbol_id];

  BindNodeToSymbol(node.id, symbol_id);

  symbol.reference_node_ids.push_back(node.id);
  symbol.reference_locations.push_back(ToLocation(node));

  m_Result.symbol_references.push_back(SymbolReference{
      .node_id = node.id,
      .symbol_id = symbol_id,
      .scope_id = CurrentScopeId(),
      .location = ToLocation(node),
      .kind = ReferenceKind::Call,
  });
}

void Resolver::ResolveExportTarget(const IdentifierASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  const std::size_t symbol_id = LookupInCurrentOrParentScopes(node.token.value);
  if (symbol_id == -1ull) {
    ReportUnknownIdentifier(node.token);
    return;
  }

  auto &symbol = m_Result.symbols[symbol_id];

  symbol.is_exported = true;

  BindNodeToSymbol(node.id, symbol_id);

  symbol.reference_node_ids.push_back(node.id);
  symbol.reference_locations.push_back(ToLocation(node));

  m_Result.symbol_references.push_back({
      .node_id = node.id,
      .symbol_id = symbol_id,
      .scope_id = CurrentScopeId(),
      .location = ToLocation(node),
      .kind = ReferenceKind::Export,
  });
}

void Resolver::DeclareFunctionParameter(const FunctionArgumentASTNode &node) {
  BindNodeToScope(node.id, CurrentScopeId());

  auto &scope = CurrentScope();

  const auto duplicate_iterator = scope.name_to_symbol.find(node.name.value);
  if (duplicate_iterator != scope.name_to_symbol.end()) {
    const auto &previous_symbol = m_Result.symbols[duplicate_iterator->second];
    ReportDuplicateDeclaration(node.name, previous_symbol);
    return;
  }

  const std::size_t shadowed_symbol_id = LookupInParentScopes(node.name.value);
  if (shadowed_symbol_id != -1ull) {
    ReportShadowingDeclaration(node.name, m_Result.symbols[shadowed_symbol_id]);
  }

  const std::size_t symbol_id = m_SymbolId++;

  m_Result.symbols.push_back(Symbol{
      .id = symbol_id,
      .name = node.name.value,
      .kind = SymbolKind::Parameter,
      .is_exported = false,
      .declaration_scope_id = scope.id,
      .declaration_node_id = node.id,
      .declaration_location = ToLocation(node),
      .reference_locations = {},
      .reference_node_ids = {},
  });

  scope.name_to_symbol.emplace(node.name.value, symbol_id);
  scope.declared_symbols.push_back(symbol_id);

  BindNodeToSymbol(node.id, symbol_id);
}

void Resolver::DeclareImportedSymbol(const Token &name_token,
                                     const std::size_t declaration_node_id) {
  auto &scope = CurrentScope();

  const auto duplicate_iterator = scope.name_to_symbol.find(name_token.value);
  if (duplicate_iterator != scope.name_to_symbol.end()) {
    const auto &previous_symbol = m_Result.symbols[duplicate_iterator->second];
    ReportDuplicateDeclaration(name_token, previous_symbol);
    return;
  }

  const std::size_t shadowed_symbol_id = LookupInParentScopes(name_token.value);
  if (shadowed_symbol_id != -1ull) {
    ReportShadowingDeclaration(name_token,
                               m_Result.symbols[shadowed_symbol_id]);
  }

  const std::size_t symbol_id = m_SymbolId++;

  m_Result.symbols.push_back({
      .id = symbol_id,
      .name = name_token.value,
      .kind = SymbolKind::Import,
      .is_exported = false,
      .declaration_scope_id = scope.id,
      .declaration_node_id = declaration_node_id,
      .declaration_location = ToLocation(name_token),
      .owned_scope_id = -1ull,
      .reference_locations = {},
      .reference_node_ids = {},
  });

  scope.name_to_symbol.emplace(name_token.value, symbol_id);
  scope.declared_symbols.push_back(symbol_id);
}

std::size_t Resolver::DeclareBuiltinSymbol(const std::string_view name,
                                           const SymbolKind kind) {
  auto &scope = CurrentScope();

  const auto iterator = scope.name_to_symbol.find(std::string(name));
  if (iterator != scope.name_to_symbol.end()) {
    return iterator->second;
  }

  const std::size_t symbol_id = m_SymbolId++;

  m_Result.symbols.push_back(Symbol{
      .id = symbol_id,
      .name = std::string(name),
      .kind = kind,
      .is_exported = false,
      .is_builtin = true,
      .declaration_scope_id = scope.id,
      .declaration_node_id = static_cast<std::size_t>(-1),
      .declaration_location = {},
      .owned_scope_id = static_cast<std::size_t>(-1),
      .reference_locations = {},
      .reference_node_ids = {},
  });

  scope.name_to_symbol.emplace(std::string(name), symbol_id);
  scope.declared_symbols.push_back(symbol_id);

  return symbol_id;
}

std::size_t Resolver::LookupInParentScopes(std::string_view name) const {
  if (m_ScopeStack.empty()) {
    return -1ull;
  }

  std::size_t current_parent_scope_id = CurrentScope().parent_scope_id;

  while (current_parent_scope_id != -1ull) {
    const auto &scope = m_Result.scopes[current_parent_scope_id];

    const auto iterator = scope.name_to_symbol.find(std::string(name));
    if (iterator != scope.name_to_symbol.end()) {
      return iterator->second;
    }

    current_parent_scope_id = scope.parent_scope_id;
  }

  return -1ull;
}

std::size_t
Resolver::LookupInCurrentOrParentScopes(std::string_view name) const {
  if (m_ScopeStack.empty()) {
    return -1ull;
  }

  std::size_t scope_id = CurrentScopeId();

  while (scope_id != -1ull) {
    const auto &scope = m_Result.scopes[scope_id];

    const auto iterator = scope.name_to_symbol.find(std::string(name));
    if (iterator != scope.name_to_symbol.end()) {
      return iterator->second;
    }

    scope_id = scope.parent_scope_id;
  }

  return -1ull;
}

std::size_t Resolver::PushScope(const ScopeKind kind, const std::size_t node_id,
                                const std::size_t parent_scope_id) {
  const std::size_t scope_id = m_ScopeId++;

  m_Result.scopes.push_back(Scope{
      .id = scope_id,
      .kind = kind,
      .parent_scope_id = parent_scope_id,
      .node_id = node_id,
      .declared_symbols = {},
      .name_to_symbol = {},
  });

  m_ScopeStack.push_back(scope_id);
  return scope_id;
}

void Resolver::PopScope() {
  if (!m_ScopeStack.empty()) {
    m_ScopeStack.pop_back();
  }
}

Scope &Resolver::CurrentScope() { return m_Result.scopes[m_ScopeStack.back()]; }

const Scope &Resolver::CurrentScope() const {
  return m_Result.scopes[m_ScopeStack.back()];
}

std::size_t Resolver::CurrentScopeId() const { return CurrentScope().id; }

void Resolver::SeedBuiltins() {
  DeclareBuiltinSymbol("print", SymbolKind::Function);
  DeclareBuiltinSymbol("input", SymbolKind::Function);
  DeclareBuiltinSymbol(IntegerTypeObject->name, SymbolKind::Type);
  DeclareBuiltinSymbol(FloatTypeObject->name, SymbolKind::Type);
  DeclareBuiltinSymbol(ArrayTypeObject->name, SymbolKind::Type);
  DeclareBuiltinSymbol(BooleanTypeObject->name, SymbolKind::Type);
  DeclareBuiltinSymbol(StringTypeObject->name, SymbolKind::Type);
  DeclareBuiltinSymbol(TypeObjectTypeObject->name, SymbolKind::Type);
  DeclareBuiltinSymbol(DictTypeObject->name, SymbolKind::Type);
  DeclareBuiltinSymbol(FunctionTypeObject->name, SymbolKind::Type);
  DeclareBuiltinSymbol(SizeIteratorTypeObject->name, SymbolKind::Type);
}

Location Resolver::ToLocation(const BaseASTNode &ast) const {
  return Location{.file_id = m_FileId, .range = ast.range};
}

Location Resolver::ToLocation(const Token &node) const {
  return Location{.file_id = m_FileId, .range = node.range};
}

std::string to_string(const SymbolKind value) {
  switch (value) {
		case SymbolKind::Constant:  return "Constant";
		case SymbolKind::Mutable:   return "Mutable";
		case SymbolKind::Function:  return "Function";
		case SymbolKind::Import:    return "Import";
		case SymbolKind::Parameter: return "Parameter";
		case SymbolKind::Type:      return "Type";
		default: assert(("Invalid value type", true));
  }
	return "";
}

std::string to_string(const ScopeKind value) {
  switch (value) {
		case ScopeKind::Global:   return "Global";
		case ScopeKind::Module:   return "Module";
		case ScopeKind::Function: return "Function";
		case ScopeKind::Class:    return "Class";
		case ScopeKind::Block:    return "Block";
		default: assert(("Invalid value type", true));
  }
	return "";
}

std::string to_string(const ReferenceKind value) {
  switch (value) {
		case ReferenceKind::Read:   return "Read";
		case ReferenceKind::Write:  return "Write";
		case ReferenceKind::Call:   return "Call";
		case ReferenceKind::Import: return "Import";
		case ReferenceKind::Export: return "Export";
		default: assert(("Invalid value type", true));
  }
	return "";
}

} // namespace yapl
