#pragma once

#include <cstdio>
#include <ostream>
#include <sstream>
#include <string>

#include "yapl/Module.hpp"
#include "yapl/values/ArrayValue.hpp"
#include "yapl/values/BooleanValue.hpp"
#include "yapl/values/BuiltinFunctionValue.hpp"
#include "yapl/values/CodeObjectValue.hpp"
#include "yapl/values/DictValue.hpp"
#include "yapl/values/FloatValue.hpp"
#include "yapl/values/FunctionValue.hpp"
#include "yapl/values/IntegerValue.hpp"
#include "yapl/values/ModuleValue.hpp"
#include "yapl/values/SizeIterator.hpp"
#include "yapl/values/TypeObjectValue.hpp"
#include "yapl/values/UndefinedValue.hpp"

using namespace yapl;

inline void init_types() {
  init_builtin_function_tp();
  init_int_tp();
  init_float_type();
  init_bool_tp();
  init_str_tp();
  init_tp_tp();
  init_dict_tp();
  init_function_tp();
  init_size_iterator_type();
  init_undefined_tp();
  init_code_object_type_object();
  init_array_tp();
  init_module_type_object();
}

inline void ltrim(std::string& s) {
	auto it = std::find_if_not(s.begin(), s.end(), [](unsigned char ch) {
		return std::isspace(ch);
	});
	s.erase(s.begin(), it);
}

inline void rtrim(std::string& s) {
	auto it = std::find_if_not(s.rbegin(), s.rend(), [](unsigned char ch) {
		return std::isspace(ch);
	});
	s.erase(it.base(), s.end());
}

inline void strip_in_place(std::string& s) {
	rtrim(s);
	ltrim(s);
}

// tokenize_text(source);
// parse_text(source);
// resolve_text(source);
// compile_text(source);

struct RunTextResult {
	std::string stdout_text;
	std::string stderr_text;

	bool success;
};

int run_diagnostics_stdin_mode(const std::filesystem::path &full_path) {
  const auto filename = full_path.filename();

  try {
    std::string text((std::istreambuf_iterator<char>(std::cin)),
                     std::istreambuf_iterator<char>());

    auto module = Module{full_path, filename.stem().string(), text};
    if (module.IsCacheValid()) {
      module.DeserializeCache();
    } else {
      module.Tokenize();
      module.Parse();
    }
    const auto parsed_unit = module.Resolve();
    const auto json = JSON{*parsed_unit};

    std::cout << json.to_string() << '\n';
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

inline auto run_text(const std::string& source) -> RunTextResult {
	init_types();
	ByteCodeVM VM{""};
	std::ostringstream out;
	VM.out = &out;

	bool success = true;
	std::string stderr_text;
	try {
		auto module = Module{"", "main", source};
		module.Tokenize();
		module.Parse();
		module.Resolve();
		module.Generate();
		module.Run(VM, VM.modules["__builtins__"]);
	} catch (std::exception& e) {
		success = false;
		stderr_text = e.what();
	}

	return {
		.stdout_text = out.str(),
		.stderr_text = stderr_text,
		.success     = success,
	};
}
