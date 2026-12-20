#define NOMINMAX
#include <windows.h>
#include <userenv.h>
#include <memory>
#include <vector>
#include <stdexcept>
#include "sandbox.h"
#include "language.hpp"
namespace bc {
namespace {
struct Handle {
	HANDLE value;
	~Handle()
	{
		if (value)
			CloseHandle(value);
	}
};
void check(BOOL ok, const char *what)
{
	if (!ok) {
		auto err = GetLastError();
		throw std::runtime_error(std::string(what) + " (" + std::to_string(err) + ")");
	}
}
} // namespace
std::string evaluate(const std::wstring &exe, const std::string &source)
{
	if (source.size() >= capacity)
		throw ScriptError(
			loc("スクリプトが実行時の容量上限を超えました。長い文字列や繰り返し処理を短くしてください。",
			    "The script exceeded the runtime size limit. Shorten long strings or loops."));
	SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
	Handle mapping{CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(Packet), nullptr)};
	check(mapping.value != nullptr, "Shared memory");
	std::unique_ptr<Packet, decltype(&UnmapViewOfFile)> data(
		static_cast<Packet *>(MapViewOfFile(mapping.value, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Packet))),
		UnmapViewOfFile);
	check(data != nullptr, "Map");
	data->size = static_cast<uint32_t>(source.size());
	memcpy(data->bytes, source.data(), source.size());
	PSID sid = nullptr;
	const auto name = L"Broadcascript.Script";
	HRESULT hr = CreateAppContainerProfile(name, L"Broadcascript", L"Script evaluator", nullptr, 0, &sid);
	if (hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS))
		hr = DeriveAppContainerSidFromAppContainerName(name, &sid);
	if (FAILED(hr))
		throw std::runtime_error("AppContainer profile " + std::to_string(hr));
	std::unique_ptr<void, decltype(&FreeSid)> releaseSid(sid, FreeSid);
	SECURITY_CAPABILITIES caps{};
	caps.AppContainerSid = sid;
	SIZE_T n = 0;
	InitializeProcThreadAttributeList(nullptr, 2, 0, &n);
	std::vector<char> buf(n);
	auto attrs = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buf.data());
	check(InitializeProcThreadAttributeList(attrs, 2, 0, &n), "Attributes");
	std::unique_ptr<std::remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>, decltype(&DeleteProcThreadAttributeList)>
		cleanup(attrs, DeleteProcThreadAttributeList);
	check(UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_SECURITY_CAPABILITIES, &caps, sizeof(caps),
					nullptr, nullptr),
	      "Capabilities");
	check(UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &mapping.value, sizeof(HANDLE),
					nullptr, nullptr),
	      "Handle list");
	Handle job{CreateJobObjectW(nullptr, nullptr)};
	check(job.value != nullptr, "Job");
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS |
						  JOB_OBJECT_LIMIT_PROCESS_MEMORY;
	limits.BasicLimitInformation.ActiveProcessLimit = 1;
	limits.ProcessMemoryLimit = 128 * 1024 * 1024;
	check(SetInformationJobObject(job.value, JobObjectExtendedLimitInformation, &limits, sizeof(limits)), "Limits");
	STARTUPINFOEXW si{};
	si.StartupInfo.cb = sizeof(si);
	si.lpAttributeList = attrs;
	PROCESS_INFORMATION pi{};
	std::wstring cmd = L"worker " + std::to_wstring(reinterpret_cast<uintptr_t>(mapping.value));
	wchar_t windows[MAX_PATH] = {};
	const auto len = GetWindowsDirectoryW(windows, MAX_PATH);
	check(len && len < MAX_PATH, "Windows directory");
	std::wstring env;
	for (auto key : {L"APPDATA", L"LOCALAPPDATA", L"SystemRoot", L"TEMP", L"TMP", L"USERPROFILE"}) {
		wchar_t value[32768];
		DWORD count = GetEnvironmentVariableW(key, value, 32768);
		if (count && count < 32768) {
			env += key;
			env += L"=";
			env += value;
			env.push_back(0);
		}
	}
	check(CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE,
			     EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT |
				     CREATE_SUSPENDED,
			     env.data(), windows, &si.StartupInfo, &pi),
	      "AppContainer");
	Handle process{pi.hProcess}, thread{pi.hThread};
	if (!AssignProcessToJobObject(job.value, process.value)) {
		TerminateProcess(process.value, 1);
		throw std::runtime_error("Worker job unavailable");
	}
	check(ResumeThread(thread.value) != DWORD(-1), "Worker start");
	if (WaitForSingleObject(process.value, 3000) != WAIT_OBJECT_0)
		throw ScriptError("Script timed out");
	DWORD result = 1;
	check(GetExitCodeProcess(process.value, &result), "Worker exit");
	if (result > 1 || data->size >= capacity)
		throw std::runtime_error("Worker failed: " + std::to_string(result));
	std::string out(data->bytes, data->size);
	if (result)
		throw ScriptError(out);
	return out;
}
} // namespace bc
