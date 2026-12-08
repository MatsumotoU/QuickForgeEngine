#pragma once
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <source_location>
#include <vector>
#include <deque>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <cstdint>

#include "design-patterns/Singleton.h"

namespace QFE {
	// ログの種類を表す列挙型.
	enum class LogLevel {
		EngineInfo,
		EditorInfo,
		Warning,
		Error
	};
	struct LogEntry {
		uint64_t sequence;
		LogLevel level;
		std::string timestamp;
		std::string message;
	};

	/**
	 * ログを出力するクラス.
	 */
	class MyDebugLog : public DESIGN::Singleton<MyDebugLog> {
		friend class Singleton<MyDebugLog>;
	public:
		/// @brief 初期化処理.
		void Initialize();
		/// @brief 終了処理.
		void Finalize();

		/// @brief ログを出力します.
		void Log(const std::string& message, const std::source_location& location = std::source_location::current(), LogLevel level = LogLevel::EngineInfo);
		std::vector<LogEntry> GetEntries();
		void ClearEntries();
		/// @brief 今までのログを取得します.
		const std::vector<std::string>* GetLog();
		/// @brief 一時的な分類わけされたログを放棄します
		void DebugLogClear();
		/// @brief ログの場所ごとに分類されたログを放棄します
		void ClearLocationLogs();

		// 分類わけされたログ
		std::vector<std::string> engineLog_;
		std::vector<std::string> editorLog_;
		std::vector<std::string> warningLog_;
		std::vector<std::string> errorLog_;

		// Luaスクリプト別ログ
		std::unordered_map<uint32_t, std::unordered_map<std::string, std::vector<std::string>>> scriptLogs_;

		// ログの場所ごとに分類されたログ.クラス,関数で分類される.
		std::unordered_map<std::string, std::unordered_map<std::string, std::deque<std::string>>> locationLogMap_;
	private:
		MyDebugLog() = default;
		~MyDebugLog() override = default;
		// コピーコンストラクタを削除
		MyDebugLog(const MyDebugLog&) = delete;
		// コピー代入演算子を削除
		MyDebugLog& operator=(const MyDebugLog&) = delete;
		// ムーブコンストラクタを削除
		MyDebugLog(MyDebugLog&&) = delete;
		// ムーブ代入演算子を削除
		MyDebugLog& operator=(MyDebugLog&&) = delete;

		std::ofstream logStream_;
		std::string logFilePath_;
		std::vector<std::string> log_;
	};

	/// @brief ログを出力する関数. 最適化オフのときのみ有効.
	/// これ自体を呼び出すときは、QFE_LOGマクロを使用してください.ifdefを毎度書く必要がなくなります.
	/// ログレベルは値、メッセージと呼び出し位置は参照で受け取る。
	void DebugLog(const std::string& message, LogLevel logLevel = LogLevel::EngineInfo, const std::source_location& location = std::source_location::current());

	/// @brief C#側から呼び出すためのログ出力関数. 最適化オフのときのみ有効.
	void DebugLogCsharp(const std::string& message);
}
