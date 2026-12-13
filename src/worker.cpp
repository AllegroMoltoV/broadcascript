#define NOMINMAX
#include <windows.h>
#include <cstdlib>
#include <quickjs.h>
#include "sandbox.h"
int main(int argc, char **argv)
{
	if (argc != 2)
		return 2;
	DWORD sandbox = 0, size = 0;
	if (!GetTokenInformation(GetCurrentProcessToken(), TokenIsAppContainer, &sandbox, sizeof(sandbox), &size) ||
	    !sandbox)
		return 3;
	auto data = static_cast<bc::Packet *>(MapViewOfFile(reinterpret_cast<HANDLE>(strtoull(argv[1], nullptr, 10)),
							    FILE_MAP_ALL_ACCESS, 0, 0, sizeof(bc::Packet)));
	if (!data || data->size >= bc::capacity)
		return 4;
	data->bytes[data->size] = 0;
	auto rt = JS_NewRuntime();
	if (!rt)
		return 5;
	JS_SetMemoryLimit(rt, 64 * 1024 * 1024);
	JS_SetMaxStackSize(rt, 512 * 1024);
	auto ctx = JS_NewContext(rt);
	if (!ctx)
		return 6;
	auto val = JS_Eval(ctx, data->bytes, data->size, "main.js", JS_EVAL_TYPE_GLOBAL);
	bool error = JS_IsException(val);
	if (error)
		val = JS_GetException(ctx);
	size_t len = 0;
	auto s = JS_ToCStringLen(ctx, &len, val);
	if (!s || len >= bc::capacity)
		return 7;
	memcpy(data->bytes, s, len);
	JS_FreeCString(ctx, s);
	if (error) {
		auto stack = JS_GetPropertyStr(ctx, val, "stack");
		auto trace = JS_ToCString(ctx, stack);
		if (trace && len + strlen(trace) + 1 < bc::capacity) {
			data->bytes[len++] = '\n';
			memcpy(data->bytes + len, trace, strlen(trace));
			len += strlen(trace);
		}
		JS_FreeCString(ctx, trace);
		JS_FreeValue(ctx, stack);
	}
	data->size = static_cast<uint32_t>(len);
	JS_FreeValue(ctx, val);
	JS_FreeContext(ctx);
	JS_FreeRuntime(rt);
	UnmapViewOfFile(data);
	return error ? 1 : 0;
}
