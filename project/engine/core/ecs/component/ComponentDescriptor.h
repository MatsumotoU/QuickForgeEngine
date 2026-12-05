#pragma once
#include <string>
#include <functional>
#include <memory>
#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include "ecs/interface/IComponentStorage.h"

namespace QFE {
	/// @brief コンポーネントストレージの制作、登録のための構造体
	struct ComponentDescriptor {
		// エンティティの旧データから、このコンポーネントの設定を取り出す。対象外なら null を返す。
		using ReadLegacyComponent = nlohmann::json (*)(const nlohmann::json&);
		/// シーン保存など外部データで使用する安定キー。
		std::string key;
		/// エディタのコンポーネント追加メニューで使用するカテゴリ名。
		std::string category;
		/// C++の型付きAPIからストレージを解決するリフレクション名。
		std::string reflectedTypeName;
		uint32_t storageIndex;
		std::function<std::unique_ptr<IComponentStorage>()> createStorageFunc;
		ReadLegacyComponent readLegacyComponent = nullptr;
	};
}
