//
// Created by lenin on 09.12.2025.
//

#include "yapl/CodeObject.hpp"

#include "yapl/JSON.hpp"
#include "yapl/ByteCode.hpp"
#include "yapl/Serialization.hpp"
#include "yapl/values/Value.hpp"
#include "yapl/values/CodeObjectValue.hpp"
#include <format>
#include <sstream>

namespace yapl {
std::vector<std::byte> Parameter::Serialize() const
{
    std::vector<std::byte> buffer;

    const auto nameLength = name.size();

    appendUint16(buffer, nameLength);
    appendStringBytes(buffer, name);
    appendByte(buffer, static_cast<std::byte>(kind));
    appendByte(buffer, static_cast<std::byte>(has_default));
    appendUint16(buffer, default_const_index);
    appendUint16(buffer, local_index);

    return buffer;
}

Parameter Parameter::Deserialize(const std::vector<std::byte> &bytes, std::size_t &offset)
{
  auto name_len = readUint16(bytes, offset);
  auto name = readStringBytes(bytes, offset, name_len);

  auto kind = readByte(bytes, offset);
  auto has_default = readByte(bytes, offset);

  auto default_const_index = readUint16(bytes, offset);
  auto local_index = readUint16(bytes, offset);

  return {
  .name = name,
  .kind = static_cast<ParamKind>(kind),
  .has_default = static_cast<bool>(has_default),
  .default_const_index = default_const_index,
  .local_index = local_index
  };
}

Parameter::operator JSON() const {
	std::string kind;
	switch(this->kind) {
		case ParamKind::Args               : kind = "ARGS"     ; break;
		case ParamKind::Kwargs             : kind = "KWARGS"   ; break;
		case ParamKind::KeywordOnly        : kind = "KW"       ; break;
		case ParamKind::PositionalOrKeyword: kind = "POS_OR_KW"; break;
	}

	return {
		{ "name",       this->name },
		{ "kind",       kind },
		{ "hasDefault", this->has_default },
		{ "constIndex", this->default_const_index },
		{ "localIndex", this->local_index },
	};
}

std::vector<std::byte> Export::Serialize() const
{
    std::vector<std::byte> buffer;

    const auto nameLength = name.size();

    appendUint16(buffer, nameLength);
    appendStringBytes(buffer, name);
    appendByte(buffer, static_cast<std::byte>(kind));
    appendUint32(buffer, index);

    return buffer;
}

Export Export::Deserialize(const std::vector<std::byte> &bytes, std::size_t &offset)
{
  auto module_name_len = readUint16(bytes, offset);
  auto module_name = readStringBytes(bytes, offset, module_name_len);

  auto kind = readByte(bytes, offset);
  auto index = readUint32(bytes, offset);

  return {
    .kind = static_cast<ExportKind>(kind),
    .index = static_cast<std::size_t>(index),
    .name = module_name,
  };
}

Export::operator JSON() const {
	std::string kind;
	switch(this->kind) {
		case ExportKind::LOCAL: kind = "LOCAL"; break;
		case ExportKind::NAME : kind = "NAME" ; break;
	}

	return {
		{ "kind",  kind },
		{ "index", index },
		{ "name",  name },
	};
}

std::vector<std::byte> CodeObject::Serialize() const
{
    std::vector<std::byte> buffer;

    // appendByte(buffer, static_cast<std::byte>(CODE_OBJECT_VERSION));
    const auto nameLength = name.size();

    appendUint16(buffer, nameLength);
    appendStringBytes(buffer, name);

    appendUint16(buffer, names.size());
    for (const std::string& currentName : names)
    {
      const auto currentNameSize = currentName.size();
      appendUint16(buffer, currentNameSize);
      appendStringBytes(buffer, currentName);
    }

    appendUint16(buffer, locals.size());
    for (const std::string& currentLocal : locals)
    {
      const auto currentLocalSize = currentLocal.size();
      appendUint16(buffer, currentLocalSize);
      appendStringBytes(buffer, currentLocal);
    }

    appendUint16(buffer, params.size());
    for (const auto& currentParam : params)
    {
      auto serializedParam = currentParam.Serialize();
      buffer.insert(buffer.end(), serializedParam.begin(), serializedParam.end());
    }

    appendUint16(buffer, constants.size());
    for (const auto& currentConst : constants)
    {
      auto serializedParam = currentConst->Serialize();
      buffer.insert(buffer.end(), serializedParam.begin(), serializedParam.end());
    }

    appendUint16(buffer, op_codes.size());
    for (const auto& currentOpCode : op_codes)
    {
      appendUint32(buffer, currentOpCode);
    }

    appendUint16(buffer, exports.size());
    for (const auto& currentExport : exports)
    {
      auto serializedExport = currentExport.Serialize();
      buffer.insert(buffer.end(), serializedExport.begin(), serializedExport.end());
    }

    return buffer;
}

CodeObject CodeObject::Deserialize(const std::vector<std::byte> &bytes, std::size_t& offset)
{
  auto module_name_len = readUint16(bytes, offset);
  auto module_name = readStringBytes(bytes, offset, module_name_len);

  auto names_len = readUint16(bytes, offset);
  std::vector<std::string> names;
  names.reserve(names_len);

  for (std::size_t i = 0; i < names_len; i++)
  {
    auto name_len = readUint16(bytes, offset);
    names.push_back(readStringBytes(bytes, offset, name_len));
  }

  auto locals_len = readUint16(bytes, offset);
  std::vector<std::string> locals;
  locals.reserve(locals_len);

  for (std::size_t i = 0; i < locals_len; i++)
  {
    auto local_len = readUint16(bytes, offset);
    locals.push_back(readStringBytes(bytes, offset, local_len));
  }

  auto params_len = readUint16(bytes, offset);
  std::vector<Parameter> params;
  params.reserve(params_len);

  for (std::size_t i = 0; i < params_len; i++)
  {
    params.push_back(Parameter::Deserialize(bytes, offset));
  }

  auto consts_len = readUint16(bytes, offset);
  std::vector<VPtr> constants;
  constants.reserve(consts_len);

  for (std::size_t i = 0; i < consts_len; i++)
  {
    constants.push_back(readValue(bytes, offset));
  }

  auto op_codes_len = readUint16(bytes, offset);
  std::vector<OpCode> op_codes;
  op_codes.reserve(op_codes_len);

  for (std::size_t i = 0; i < op_codes_len; i++)
  {
    op_codes.push_back(static_cast<OpCode>(readUint32(bytes, offset)));
  }

  return {
    .op_codes  = std::move(op_codes),
    .name      = module_name,
    .constants = std::move(constants),
    .locals    = std::move(locals),
    .names     = std::move(names),
    .params    = std::move(params)
  };
}

auto PrintConstants(
	std::ostream& out,
	const std::vector<std::shared_ptr<Value>>& constants,
	size_t indent_count = 2
)
{
	if (constants.empty()) return;

	auto indent = std::string(indent_count, ' ');
	out << "CONSTANTS:\n";
	for (size_t i = 0; i < constants.size(); i++) 
		out << indent << "[" << i << "] " << constants[i]->print() << "\n";
	out << "\n";
}

auto PrintStrings(
	std::ostream& out,
	const std::vector<std::string>& vector,
	std::string_view name,
	size_t indent_count = 2
)
{
	if (vector.empty()) return;

	auto indent = std::string(indent_count, ' ');
	out << name << ":\n";
	for (size_t i = 0; i < vector.size(); i++) 
		out << indent << "[" << i << "] " << vector[i] << "\n";
	out << "\n";
}

auto PrintParams(
	std::ostream& out,
	const std::vector<Parameter>& params,
	const std::vector<std::shared_ptr<Value>>& constants,
	size_t indent_count = 2
)
{
	if (params.empty()) return;

	auto indent = std::string(indent_count, ' ');
	out << "PARAMS:\n";
	for (size_t i = 0; i < params.size(); i++) {
		auto item = params[i];
		out << indent << "[" << i << "] ";
		switch (item.kind) {
			case ParamKind::PositionalOrKeyword:      break;
			case ParamKind::KeywordOnly: out << "=";  break;
			case ParamKind::Args:	       out << "*";  break;
			case ParamKind::Kwargs:	     out << "**"; break;
		}
		out << item.name;
		if (item.has_default) out << " = " << constants[item.default_const_index]->print();
		out << '\n';
	}
	out << "\n";
}

auto PrintExports(
	std::ostream& out,
	const std::vector<Export>& exports,
	size_t indent_count = 2
)
{
	if (exports.empty()) return;
		
	auto indent = std::string(indent_count, ' ');
	out << "EXPORTS:\n";
	for (size_t i = 0; i < exports.size(); i++) 
		out << indent << "[" << i << "] " << exports[i].name << "\n";
	out << "\n";
}

auto PrintInstructions(
	std::ostream& out,
	const std::vector<OpCode>& opcodes,
	const std::vector<std::shared_ptr<Value>>& constants,
	const std::vector<std::string>& names,
	const std::vector<std::string>& locals,
	size_t indent_count = 2
)
{
	if (opcodes.empty()) return;
		
	auto indent = std::string(indent_count, ' ');
	out << "INSTRUCTIONS:\n";
	out << R"(
===============================================
INDEX     INSTRUCTION      OPERANDS    
===============================================
)";
	for (size_t i = 0; i < opcodes.size(); i++) {
		OpCode opcode = opcodes[i];
		auto& metadata = OPCODE_METADATA.at(opcode);
		out << std::setw(5)  << std::setfill('0') << std::right << i << "     ";
		out << std::setw(12) << std::setfill(' ') << std::left << metadata.name << "     ";
		size_t op_len = metadata.operands.size();
		for (size_t op = 0; op < op_len; op++) {
			auto& operand = metadata.operands.at(op);
			if (!operand.name.empty()) out << operand.name << "=";
			switch (operand.kind) {
				case Count         : out << opcodes[++i]                                                        ; break;
				case ConstantIndex : out << "const[" << opcodes[++i] << "] = " << constants[opcodes[i]]->print(); break;
				case LocalIndex    : out << "local[" << opcodes[++i] << "] = " << locals[opcodes[i]]            ; break;
				case NameIndex     : out << "names[" << opcodes[++i] << "] = " << names[opcodes[i]]             ; break;
				case JumpOffset    : out << (int32_t)opcodes[++i]                                               ; break;
				case UnaryOperator : out << unary_op_to_string((UnaryOp)opcodes[++i])                           ; break;
				case BinaryOperator: out << binary_op_to_string((BinaryOp)opcodes[++i])                         ; break;
			}
			if(op != op_len - 1) out << ", ";
		}
		out << '\n';
	}

	out << "\n";
}

auto CodeObject::Print(std::ostream& out, std::string parent) const -> void 
{
	std::ostringstream sconst, slocals, snames, sparams, sexports, sopcodes;
	PrintConstants(sconst, this->constants);
	PrintStrings(slocals, this->locals, "LOCALS");
	PrintStrings(snames, this->names, "NAMES");
	PrintParams(sparams, this->params, this->constants);
	PrintExports(sexports, this->exports);
	PrintInstructions(sopcodes, this->op_codes, this->constants, this->names, this->locals);

	out << std::format(R"(
========== {} {} ==========

{}{}{}{}{}{}
	)", this->module ? "MODULE" : "FUNCTION",
			parent.empty() ? this->name : parent + "." + this->name,
			sconst.str(),
			slocals.str(),
			snames.str(),
			sparams.str(),
			sexports.str(),
			sopcodes.str()
			);

	for (const auto& constant : this->constants)  {
		std::string new_parent = parent.empty() ? this->name : parent + "." + this->name;
		if (constant->type == VALUE_TYPE::CODE_OBJECT) {
			as_code_obj(constant.get())->code_object->Print(out, new_parent);
		}
	}
}

CodeObject::operator JSON() const {
	JSONArray opcodes, constants;

	size_t len = this->op_codes.size();
	for (size_t i = 0; i < len; i++) {
		OpCode opcode = this->op_codes[i];
		auto& metadata = OPCODE_METADATA[opcode];
		size_t index = i;

		JSONArray operands;
		size_t op_len = metadata.operands.size();
		for (size_t op = 0; op < op_len; op++) {
			auto& operand = metadata.operands.at(op);

			JSONObject operand_obj;
			operand_obj["name"] = std::string(operand.name);
			operand_obj["value"] = (int)op_codes[++i];
			switch (operand.kind) {
				case Count         : operand_obj["kind"] = "count";  break;
				case ConstantIndex : operand_obj["kind"] = "const";  break;
				case LocalIndex    : operand_obj["kind"] = "local";  break;
				case NameIndex     : operand_obj["kind"] = "name";   break;
				case JumpOffset    : operand_obj["kind"] = "jump";   break;
				case UnaryOperator : operand_obj["kind"] = "unary";  operand_obj["value"] = std::string(unary_op_to_string((UnaryOp)op_codes[i]));  break;
				case BinaryOperator: operand_obj["kind"] = "binary"; operand_obj["value"] = std::string(binary_op_to_string((BinaryOp)op_codes[i])); break;
			}
			operands.emplace_back(std::move(operand_obj));
		}
		opcodes.push_back({
			{"index",    index},
			{"opcode",   metadata.name.data()},
			{"operands", operands},
		});
	}

	for (const auto& constant : this->constants) {
		constants.push_back({
			{ "type",  value_type_to_string(constant->type) },
			{ "value", constant->type == VALUE_TYPE::CODE_OBJECT ? JSON{*as_code_obj(constant.get())->code_object} : constant->print() },
		});
	}

	return {
		{ "isModule", this->module },
		{ "name",     this->name },
		{ "names",    this->names },
		{ "locals",   this->locals },
		{ "params",   this->params },
		{ "exports",  this->exports },
		{ "constants",constants },
		{ "opcodes",  opcodes },
	};
}

}
