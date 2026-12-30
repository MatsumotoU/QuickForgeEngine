#include "ErrorList.h"
#include <stdexcept>

void QFE::DebugBreak() {
	// コンパイラ認識
#if defined(_MSC_VER)// Visual Studio (MSVC)用
	__debugbreak();
#else
	QFE_LOG("Debug break is not supported on this compiler.");
#endif
}

void QFE::ReportUserError(const std::string& message, UserError)
{
	QFE_LOG("User Error: " + message, LogLevel::Error);
}

void QFE::ReportSystemError(const std::string& message, SystemError) {
	// 通常ログが無効な構成でも停止の原因を残す
	QFE::DebugLog("System Error: " + message, LogLevel::Error);
	QFE_DEBUG_BREAK();
	throw std::runtime_error(message);
}
