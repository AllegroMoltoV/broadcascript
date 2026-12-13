#include "sandbox.h"
#include <iostream>
#include <stdexcept>

int wmain(int argc, wchar_t **argv)
{
	if (argc != 2)
		return 1;
	try {
		auto check = [&](const std::string &s) {
			return bc::evaluate(argv[1], s);
		};
		if (check("21*2") != "42" ||
		    check("typeof process + typeof fetch + typeof require") != "undefinedundefinedundefined")
			return 2;
		auto reject = [&](const char *program, const char *expected) {
			try {
				check(program);
			} catch (const std::runtime_error &e) {
				if (std::string(e.what()).find(expected) != std::string::npos)
					return;
				throw;
			}
			throw std::runtime_error("Script was not rejected");
		};
		reject("throw Error('test')", "main.js:1");
		reject("while(true){}", "timed out");
		reject("'x'.repeat(3000000)", "Worker failed: 7");
		reject("new ArrayBuffer(128*1024*1024)", "Error");
		return check("1+1") != "2";
	} catch (const std::exception &e) {
		std::cerr << e.what();
		return 4;
	}
}
