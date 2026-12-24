#pragma once

#include "yapl/JSON.hpp"
#include "yapl/Position.hpp"

namespace yapl {

enum class DiagnosticSeverity : std::uint8_t {
  Info,
  Warning,
  Error,
};

enum class DiagnosticCode : std::uint16_t {
  UnknownIdentifier,
  DuplicateDeclaration,
  ShadowingDeclaration,
  ConstReassignment,
  InvalidReturn,
  InvalidBreak,
  InvalidContinue,
  UseBeforeDeclaration,
  UseBeforeInitialization,
  NotCallable,
  ArityMissmatch,
  InternalResolverError,
  InvalidModuleScope,
	TooManyArguments,
	InvalidBinary,
};

auto to_string(DiagnosticSeverity value) -> std::string;
auto to_string(DiagnosticCode value)     -> std::string;

struct Snippet {
	Location location;
	std::string message;

  operator yapl::JSON() const;
};

struct Diagnostic {
  DiagnosticSeverity severity;
  DiagnosticCode code;
	std::string message, help;
	std::vector<Snippet> snippets;

	Diagnostic(DiagnosticSeverity severity, DiagnosticCode code, std::string message)
		:severity(severity), code(code), message(std::move(message)) {};

	template <typename ...Args>
	static auto Info(DiagnosticCode code, std::format_string<Args...> message, Args&&... args) -> Diagnostic {
		return Diagnostic{ DiagnosticSeverity::Info, code, std::format(message, std::forward<Args>(args)...) };
	}
	template <typename ...Args>
	static auto Warning(DiagnosticCode code, std::format_string<Args...> message, Args&&... args) -> Diagnostic {
		return Diagnostic{ DiagnosticSeverity::Warning, code, std::format(message, std::forward<Args>(args)...) };
	}
	template <typename ...Args>
	static auto Error(DiagnosticCode code, std::format_string<Args...> message, Args&&... args) -> Diagnostic {
		return Diagnostic{ DiagnosticSeverity::Error, code, std::format(message, std::forward<Args>(args)...) };
	}

	template <typename ...Args>
	auto&& Label(this auto&& self, const Location& location, std::format_string<Args...> message, Args&&... args) {
		self.snippets.emplace_back(location, std::format(message, std::forward<Args>(args)...));
		return std::forward<decltype(self)>(self);
	}

	template <typename ...Args>
	auto&& Help(this auto&& self, std::format_string<Args...> message, Args&&... args) {
		self.help = std::format(message, std::forward<Args>(args)...);
		return std::forward<decltype(self)>(self);
	}

  operator yapl::JSON() const;
	auto Print(std::ostream& out, std::span<std::string> lines, std::string_view filename) const -> void;
};


}
