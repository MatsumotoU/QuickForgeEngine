#pragma once
#include "ComponentStorage.h"
#include <memory>
#include <string>
#include <unordered_map>
#include <functional>

namespace QFE {
	/// 名前と生成関数だけを共有し、コンポーネントの実データはシーンごとに持つ。
	class StaticComponentRegistry {
	public:
		/// @brief 型名に対応するコンポーネントを登録します。既存の登録がある場合は上書きしません。
		/// @tparam T 登録するコンポーネント型です。型名を取得するGetTypeName()と、対応するストレージを生成できる必要があります。
		/// @return 登録に成功した場合はtrue、型名が空または同名の型が既に登録されている場合はfalseです。
		template<class T>
		bool Regist() {
			const auto name = T::GetTypeName();
			// 保存名が衝突した場合は、先に登録した型を上書きしない。
			return !name.empty() && storageFactories_.try_emplace(name, []() -> std::unique_ptr<IComponentStorage> {
				return std::make_unique<ComponentStorage<T>>();
			}).second;
		}

		/// @brief コンポーネントが登録済みか確認します.あったらtrue
		bool Contains(const std::string& name) const;

		/// @brief 登録されているファクトリからコンポーネントストレージを作成します。
		/// @return ストレージ名をコンポーネントストレージへの一意なポインターに対応付けたマップ。
		std::unordered_map<std::string, std::unique_ptr<IComponentStorage>> CreateStorages() const;

	private:
		std::unordered_map<std::string, std::function<std::unique_ptr<IComponentStorage>()>> storageFactories_;
	};
}
