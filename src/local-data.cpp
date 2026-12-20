#define NOMINMAX
#include <windows.h>
#include <QByteArray>
#include <stdexcept>
#include "language.hpp"
namespace bc {
QByteArray protectLocalData(QByteArray value, bool encrypt)
{
	DATA_BLOB in{DWORD(value.size()), reinterpret_cast<BYTE *>(value.data())}, out{};
	bool ok =
		encrypt ? CryptProtectData(&in, L"Broadcascript", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
					   &out)
			: CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out);
	if (!ok)
		throw std::runtime_error(loc("APIキーを処理できません。設定で再登録してください。",
					     "Could not access the API key. Set it again in Settings."));
	QByteArray result(reinterpret_cast<char *>(out.pbData), out.cbData);
	SecureZeroMemory(out.pbData, out.cbData);
	LocalFree(out.pbData);
	return result;
}
} // namespace bc
