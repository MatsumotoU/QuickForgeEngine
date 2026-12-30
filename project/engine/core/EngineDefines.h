#pragma once
#include "logger/MyDebugLog.h"
#include "error/ErrorList.h"
#include "ecs/component/Archive.h"

namespace QFE {
#if defined(_MSC_VER)

#define QFE_NOOP(...) __noop(__VA_ARGS__)
#else
#define QFE_NOOP(...) ((void)0)
#endif

// 最適化した開発ビルドでもログを残す
#if defined(USE_LOG) || defined(QFE_OPTIMIZE_OFF)
#define QFE_LOG(...) QFE::DebugLog(__VA_ARGS__)
#else
#define QFE_LOG(...) QFE_NOOP(__VA_ARGS__)
#endif

/// @brief 致命的なエラーは最適化やログ設定にかかわらず例外で呼び出し側へ伝える
#define QFE_REPORT_SYSTEM_ERROR(message, error) QFE::ReportSystemError(message, error)

// ブレークと計測の有効化はログ設定から独立させる
#ifdef QFE_OPTIMIZE_OFF
/// @brief スコーププロファイルを記録するマクロ.
#define QFE_PROFILE_SCOPE QFE::ScopeProfile scopeProfile##__LINE__(__FUNCTION__)
/// @brief デバッグブレークを行うマクロ.
#define QFE_DEBUG_BREAK() QFE::DebugBreak()
/// @brief 開発時に回復可能なユーザーエラーを報告する
#define QFE_REPORT_USER_ERROR(message, error) QFE::ReportUserError(message, error)
#else // === 最適化 ===
#define QFE_PROFILE_SCOPE QFE_NOOP()
#define QFE_DEBUG_BREAK() QFE_NOOP()
#define QFE_REPORT_USER_ERROR(message, error) QFE_NOOP(message, error)
#endif

// リフレクション用マクロ
#define QFE_REFLECT_BEGIN(ClassName) \
    static std::string GetTypeName() { return #ClassName; } \
    void Reflect(QFE::Archive& ar) {

#define QFE_REFLECT_MEMBER(MemberName) \
        ar.Process(#MemberName, MemberName);

#define QFE_REFLECT_END() \
    }

}
