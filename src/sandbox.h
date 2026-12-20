#pragma once
#include <cstdint>
#include <string>
#include <stdexcept>
namespace bc {
struct ScriptError : std::runtime_error {
	using std::runtime_error::runtime_error;
};
constexpr size_t capacity = 2 * 1024 * 1024;
struct Packet {
	uint32_t size;
	char bytes[capacity];
};
std::string evaluate(const std::wstring &exe, const std::string &source);
} // namespace bc
