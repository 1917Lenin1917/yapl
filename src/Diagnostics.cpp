#include <algorithm>
#include <cassert>
#include <cstddef>
#include <ranges>
#include <tuple>
#include <map>

#include "yapl/Diagnostics.hpp"

namespace yapl {

auto to_string(const DiagnosticSeverity value) -> std::string {
  switch (value) {
		case DiagnosticSeverity::Info:    return "Info";
		case DiagnosticSeverity::Warning: return "Warning";
		case DiagnosticSeverity::Error:   return "Error";
		default: assert(("Invalid value type", false));
  }
	return "";
}

std::string to_string(const DiagnosticCode value) {
  switch (value) {
		case DiagnosticCode::TooManyArguments:        return "TooManyArguments";
		case DiagnosticCode::UnknownIdentifier:       return "UnknownIdentifier";
		case DiagnosticCode::DuplicateDeclaration:    return "DuplicateDeclaration";
		case DiagnosticCode::ShadowingDeclaration:    return "ShadowingDeclaration";
		case DiagnosticCode::ConstReassignment:       return "ConstReassignment";
		case DiagnosticCode::InvalidReturn:           return "InvalidReturn";
		case DiagnosticCode::InvalidBreak:            return "InvalidBreak";
		case DiagnosticCode::InvalidContinue:         return "InvalidContinue";
		case DiagnosticCode::InvalidModuleScope:      return "InvalidModuleScope";
		case DiagnosticCode::UseBeforeDeclaration:    return "UseBeforeDeclaration";
		case DiagnosticCode::UseBeforeInitialization: return "UseBeforeInitialization";
		case DiagnosticCode::NotCallable:             return "NotCallable";
		case DiagnosticCode::ArityMissmatch:          return "ArityMissmatch";
		case DiagnosticCode::InternalResolverError:   return "InternalResolverError";
		case DiagnosticCode::InvalidBinary:           return "InvalidBinary";
		default: assert(("Invalid value type", false));
  }
	return "";
}

Snippet::operator JSON() const {
	return {
		{"location", location},
		{"message" , message},
	};
}

Diagnostic::operator JSON() const {
  return {
		{"severity", to_string(severity)},
		{"code"    , to_string(code)},
		{"message" , message},
		{"help"    , help},
		{"snippets", snippets},
  };
}

namespace chars {
	constexpr std::string_view Horizontal  = "─";
	constexpr std::string_view Vertical    = "│";
	constexpr std::string_view TopLeft     = "╭";
	constexpr std::string_view TopRight    = "╮";
	constexpr std::string_view BottomLeft  = "╰";
	constexpr std::string_view BottomRight = "╯";

	constexpr std::string_view BranchRight = "├";
	constexpr std::string_view BranchLeft  = "┤";
	constexpr std::string_view BranchDown  = "┬";
	constexpr std::string_view BranchUp    = "┴";
	constexpr std::string_view Cross       = "┼";

	constexpr std::string_view Gap         = "┊";
	constexpr std::string_view ArrowRight  = "▶";
	constexpr std::string_view ArrowLeft   = "◀";
	constexpr std::string_view ArrowUp     = "▲";
	constexpr std::string_view ArrowDown   = "▼";
};

namespace colors {
	constexpr std::string_view Reset     = "\033[0m";
	constexpr std::string_view Bold      = "\033[1m";
	constexpr std::string_view Dim       = "\033[2m";

	constexpr std::string_view Error     = "\033[1;31m";
	constexpr std::string_view Warning   = "\033[1;33m";
	constexpr std::string_view Info      = "\033[1;36m";

	constexpr std::string_view Border    = "\033[94m";
	constexpr std::string_view Secondary = "\033[36m";
	constexpr std::string_view Help      = "\033[32m";
}

enum Direction : uint8_t {
	None  = 0,
	Up    = 1 << 0,
	Right = 1 << 1,
	Down  = 1 << 2,
	Left  = 1 << 3,
};

constexpr std::array<std::string_view, 16> glyphs = {
	" ", // 0000
	"╵", // 0001 Up
	"╶", // 0010 Right
	"╰", // 0011 Up + Right
	"╷", // 0100 Down
	"│", // 0101 Up + Down
	"╭", // 0110 Right + Down
	"├", // 0111 Up + Right + Down
	"╴", // 1000 Left
	"╯", // 1001 Up + Left
	"─", // 1010 Right + Left
	"┴", // 1011 Up + Right + Left
	"╮", // 1100 Right + Down + Left
	"┤", // 1101 Up + Down + Left
	"┬", // 1110 Right + Down + Left
	"┼", // 1111 All
};

struct DiagnosticLine {
	std::size_t line;
	std::vector<const Snippet*> locations;
};

struct DiagnosticEvents {
	std::vector<std::size_t> starts;
	std::vector<std::size_t> ends;
};

auto PrepareDiagnostics(const std::vector<Snippet>& snippets) -> std::tuple<std::vector<DiagnosticLine>, std::map<std::size_t, DiagnosticEvents>, std::size_t> {
	std::vector<DiagnosticLine> dls;
	std::map<std::size_t, DiagnosticEvents> events;

	for (size_t i = 0; i < snippets.size(); i++) {
		auto& snippet = snippets[i];
		auto start = snippet.location.range.start.line;
		auto end   = snippet.location.range.end.line; 
		if (start == end) {
			bool pushed = false;
			for (auto& dl : dls) {
				if (dl.line == start) {
					pushed = true;
					dl.locations.push_back(&snippet);
				}
			}
			if (!pushed) dls.push_back({start, {&snippet}});
		} else {
			events[start].starts.push_back(i);
			events[end].ends.push_back(i);
		}
	}

	std::size_t active = 0, max_cols = 0;
	for (const auto& [line, event] : events) {
		active += event.starts.size();
		max_cols = std::max(max_cols, active);
		active -= event.ends.size();
	}

	for (auto& dl : dls) {
		std::ranges::sort(dl.locations, {}, [](const Snippet* snippet) {
			return snippet->location.range.start.character;
		});
	}
	return {std::move(dls), std::move(events), max_cols};
}


std::tuple<size_t, size_t, size_t> get_range(const Snippet& snippet) {
	size_t sstart = snippet.location.range.start.character;
	size_t send   = snippet.location.range.end.character;
	size_t smid   = sstart + (send - sstart) / 2;

	return { sstart, send, smid };
}

// TODO: replace passing filename and lines with an instance of source manager
auto Diagnostic::Print(std::ostream& out, std::span<std::string> lines, std::string_view filename) const -> void {
	size_t max_w = 2;
	std::string empty_line(max_w+2, ' ');
	auto [single, multi, max_cols] = PrepareDiagnostics(this->snippets);

	out << std::format("{}[{}] {}\n", to_string(this->severity), to_string(this->code), this->message);
	// TODO: тут надо будет по строчкам отрисовывать

	// For now we don't join locations in one file together. Each location has its own header
	// This simple version is also wrong, since we can have multiple locations on the same line!
	// So we have to figure out how many single-line locations are on that line before actually rendering them
	for (size_t i = 0; i < single.size(); i++) {
		auto& [line, snippets] = single[i];
			
		auto corner_char = glyphs[Direction::Right | Direction::Down | (i && Direction::Up)];
		out << empty_line << corner_char << chars::Horizontal << " " << filename << ":" << line+1 << "\n";
		out << empty_line << chars::Vertical << "\n";
		out << " " << std::setw(max_w) << line+1 << " " << chars::Vertical << " " << lines[line] << "\n";

		// then we calculate underlines for each snippet in the location
		out << empty_line << chars::Vertical << " ";
		std::vector<std::string> buffer(lines[line].size(), " ");

		for (const auto& snippet : snippets) {
			auto [sstart, send, smid] = get_range(*snippet);
			for (size_t col = sstart; col <= send; col++) {
				buffer[col] = chars::Horizontal;
				if (col == smid) buffer[col] = chars::BranchDown;
			}
		}
		out << std::ranges::to<std::string>(buffer | std::views::join) << "\n";

		// Then we have to go down for N line, where N is the amount of snippets
		for (size_t idx = 0; idx < snippets.size(); idx++) {
			std::vector<std::string> buffer(lines[line].size() + 3, " ");
			// Then we draw straight lines
			for (size_t x = 0; x < snippets.size() - 1 - idx; x++) {
				auto& snippet = snippets[x];
				auto [sstart, send, smid] = get_range(*snippet);
				buffer[smid] = chars::Vertical;
			}
			// And then the message

			auto& snippet = snippets[snippets.size() - 1 - idx];
			auto [sstart, send, smid] = get_range(*snippet);
			auto [lstart, lend, lmid] = get_range(*snippets.back());
			buffer[smid]   = chars::BottomLeft;
			auto last = snippets.back();
			auto diff = lmid - smid;
			for (size_t j = 1; j <= diff + 1; j++) {
				buffer[smid+j] = chars::Horizontal;
			}
			buffer[smid+diff+2] = " ";
			buffer[smid+diff+3] = snippet->message;


			out << empty_line << chars::Vertical << " ";
			out << std::ranges::to<std::string>(buffer | std::views::join) << "\n";
		}

		out << empty_line << chars::Vertical << "\n";
	}

}
}
