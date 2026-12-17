#include <catch2/catch_test_macros.hpp>
#include "../helpers.hpp"

auto check_stdout(std::string source, std::string expected_output) -> void {
	auto result = run_text(source);
	strip_in_place(result.stdout_text);
	REQUIRE(result.success == true);
	CHECK(result.stdout_text == expected_output);
}

auto check_stderr(std::string source, std::string expected_code) -> void {
	auto result = run_text(source);
	REQUIRE(result.success == false);
	CHECK(result.stderr_text.contains(expected_code));
}

TEST_CASE("Positional arguments", "[language][functions]") {
	SECTION("Without arguments") {
		check_stdout(
		R"(
			fn foo() { }
			foo()
		)",
		""
		);
	}

	SECTION("Single argument") {
		check_stdout(
		R"(
			fn foo(a) { print(a) }
			foo(1)
		)",
		"1"
		);
	}

	SECTION("Multiple arguments") {
		check_stdout(
		R"(
			fn foo(a, b, c) { print(a, b, c) }
			foo(1, 2, 3)
		)",
		"1 2 3"
		);
	}

	SECTION("Can be keyword as well") {
		check_stdout(
		R"(
			fn foo(a, b) { print(a, b) }
			foo(1, b=10)
		)",
		"1 10"
		);
	}

	SECTION("Can be keyword as well, mixed order") {
		check_stdout(
		R"(
			fn foo(a, b) { print(a, b) }
			foo(b=10, 1)
		)",
		"1 10"
		);
	}

	SECTION("Require arguments, none provided") {
		check_stderr(
		R"(
			fn foo(a, b, c) { print(a, b, c) }
			foo()
		)",
		"MISSING_ARGS"
		);
	}

	SECTION("Not enough arguments") {
		check_stderr(
		R"(
			fn foo(a, b, c) { print(a, b, c) }
			foo(1, 2)
		)",
		"MISSING_ARGS"
		);
	}

	SECTION("Too many arguments") {
		check_stderr(
		R"(
			fn foo(a, b, c) { print(a, b, c) }
			foo(1, 2, 3, 4)
		)",
		"TOO_MANY_ARGS"
		);
	}

}

TEST_CASE("Keyword arguments", "[language][functions]") {
	SECTION("Single argument") {
		check_stdout(
		R"(
			fn foo(=a) { print(a) }
			foo(a="foo")
		)",
		"foo"
		);
	}

	SECTION("Multiple arguments") {
		check_stdout(
		R"(
			fn foo(=a, =b) { print(a, b) }
			foo(a="foo", b="bar")
		)",
		"foo bar"
		);
	}

	SECTION("Multiple arguments, different order") {
		check_stdout(
		R"(
			fn foo(=a, =b) { print(a, b) }
			foo(b="bar", a="foo")
		)",
		"foo bar"
		);
	}
}
// TEST_CASE("Keyword-only arguments", "[language][functions]")
// TEST_CASE("Variadic positional arguments", "[language][functions][args]")
// TEST_CASE("Variadic keyword arguments", "[language][functions][kwargs]")
// TEST_CASE("Mixed argument binding", "[language][functions]")
// TEST_CASE("Invalid function calls", "[language][functions][errors]")
// TEST_CASE("Function return values", "[language][functions]")
// TEST_CASE("Nested function calls", "[language][functions]")
// TEST_CASE("Recursive function calls", "[language][functions]")
// TEST_CASE("Functions as values", "[language][functions]")

// If function value is unused, it shouldn't just hang on the stack, test for that as well.
