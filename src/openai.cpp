#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <QByteArray>
#include <stdexcept>
#include <string>
#include "language.hpp"
namespace bc {
QByteArray protectLocalData(QByteArray value, bool encrypt);
struct InternetHandle {
	HINTERNET h;
	~InternetHandle()
	{
		if (h)
			WinHttpCloseHandle(h);
	}
};
QByteArray requestAI(QByteArray encrypted, const QByteArray &payload)
{
	auto key = protectLocalData(encrypted, false);
	const auto check = [](bool ok) {
		if (!ok)
			throw std::runtime_error(loc("OpenAIへの接続に失敗しました。ネットワークを確認してください。",
						     "Could not connect to OpenAI. Check your internet connection."));
	};
	InternetHandle session{WinHttpOpen(L"Broadcascript", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)};
	check(session.h && WinHttpSetTimeouts(session.h, 10000, 10000, 30000, 90000));
	InternetHandle host{WinHttpConnect(session.h, L"api.openai.com", INTERNET_DEFAULT_HTTPS_PORT, 0)};
	check(host.h);
	InternetHandle req{
		WinHttpOpenRequest(host.h, L"POST", L"/v1/responses", nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE)};
	DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
	check(req.h && WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy));
	auto headers = std::wstring(L"Content-Type: application/json\r\nAuthorization: Bearer ") +
		       std::wstring(key.begin(), key.end());
	key.fill(0);
	if (payload.size() > MAXDWORD)
		throw std::runtime_error(loc(
			"素材の合計サイズが大きすぎて送信できません。不要な素材をプロジェクトの外に移してから再度依頼してください。",
			"The assets are too large to send together. Move unused assets outside the project and try again."));
	BOOL sent = WinHttpSendRequest(req.h, headers.c_str(), DWORD(headers.size()),
				       const_cast<char *>(payload.constData()), DWORD(payload.size()),
				       DWORD(payload.size()), 0);
	SecureZeroMemory(headers.data(), headers.size() * sizeof(wchar_t));
	check(sent && WinHttpReceiveResponse(req.h, nullptr));
	DWORD status = 0, size = sizeof status;
	check(WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size,
				  nullptr));
	if (status == 401)
		throw std::runtime_error(loc("OpenAIの認証に失敗しました。設定でAPIキーを確認してください。",
					     "OpenAI authentication failed. Check your API key in Settings."));
	if (status != 200)
		throw std::runtime_error(
			loc("OpenAIから回答を取得できませんでした。時間をおいて再度依頼してください。繰り返し発生する場合はエラー番号を控えてください。HTTP ",
			    "Could not get a response from OpenAI. Wait a moment and retry. If this continues, note the error number. HTTP ") +
			std::to_string(status));
	QByteArray buffer;
	char chunk[16384];
	DWORD count;
	do {
		check(WinHttpReadData(req.h, chunk, sizeof chunk, &count));
		buffer.append(chunk, count);
	} while (count);
	return buffer;
}
} // namespace bc
