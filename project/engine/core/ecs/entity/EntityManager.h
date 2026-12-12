#pragma once
#include "ecs/component/ComponentStorage.h"
#include <cstddef>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <set>
#include <memory>
#include <utility>
#include <nlohmann/json.hpp>
#include "ecs/component/JsonArchive.h"
#include "ecs/component/StaticComponentRegistry.h"
#include "ecs/interface/IEntityManager.h"

namespace QFE {
	class EntityManager final: public IEntityManager {
	private:
		// 生成後は外部レジストリを参照せず、名前から直接プールを引く。
		std::unordered_map<std::string, std::unique_ptr<IComponentStorage>> componentStorages;
		uint32_t nextEntityId_;
		std::unordered_set<uint32_t> activeEntityIds_;
		std::vector<uint32_t> entitiesToRemove_;

		IComponentStorage* FindStorage(const std::string& name) const {
			auto it = componentStorages.find(name);
			return it == componentStorages.end() ? nullptr : it->second.get();
		}

		template<class T>
		ComponentStorage<T>* FindStorage() const {
			static const std::string name = T::GetTypeName();
			// 未登録の別の型が同名でも、誤った型のプールとして扱わない。
			return dynamic_cast<ComponentStorage<T>*>(FindStorage(name));
		}
	public:
		~EntityManager() = default;
		EntityManager(const EntityManager&) = delete;
		EntityManager& operator=(const EntityManager&) = delete;
		EntityManager(EntityManager&&) = delete;
		EntityManager& operator=(EntityManager&&) = delete;

		/// 登録済みの型だけをこのシーンに取り込む。
		explicit EntityManager(const StaticComponentRegistry& registry);
		/// @brief フレームの終了時に、削除予定のエンティティを削除する。
		void EndFrame();

		/// @brief エンティティマネージャをJSONにシリアライズする。
		nlohmann::json Serialize() const;
		/// @brief エンティティのコンポーネントをJSONにシリアライズする。
		nlohmann::json SerializeComponent(uint32_t entityId, const std::string& componentTypeName) const;
		/// @brief エンティティのコンポーネントをJSONにシリアライズする。
		nlohmann::json SerializeEntityComponents(uint32_t entityId) const;
		/// @brief エンティティのコンポーネントをJSONから復元する。
		void DeserializeEntityComponents(uint32_t entityId, const nlohmann::json& componentsJson);

		/// @brief エンティティIDから、コンポーネント型名の一覧を取得する。
		std::vector<std::string> GetComponentTypeNames(uint32_t entityId) const;
		/// @brief 登録されている全てのコンポーネント型名の一覧を取得する。
		std::vector<std::string> GetAllComponentTypeNames() const;

		/// @brief エンティティIDとコンポーネント型名から、コンポーネントの生ポインタを取得する。
		void* GetComponentRaw(uint32_t entityId, const char* componentTypeName) override;
		/// @brief エンティティIDとコンポーネント型名から、コンポーネントを削除する。
		void RemoveComponent(uint32_t entityId, const char* componentTypeName) override;

		/// @brief エンティティマネージャをリセットする。全てのエンティティとコンポーネントを削除する。
		void ResetEntity();
		/// @brief エンティティを即座に削除する。フレーム終了時の削除予定リストには追加されない。
		void InstantRemoveEntity(uint32_t id);
		/// @brief 新しいエンティティを作成する。新しいエンティティIDを返す。
		uint32_t CreateEntity() override;
		/// @brief 指定したIDでエンティティを強制的に作成する。
		bool ForceCreateEntity(uint32_t id);
		/// @brief エンティティを削除予定リストに追加する。フレーム終了時に削除される。
		void RemoveEntity(uint32_t id) override;
		/// @brief エンティティの削除予定を取り消す。
		void CancelEntityRemoval(uint32_t id);
		/// @brief 指定したエンティティの子孫エンティティIDを取得する。
		std::vector<uint32_t> GetDescendantEntityIds(uint32_t id) const;
		/// @brief エンティティが有効かどうかを判定する。
		bool IsActiveEntity(uint32_t id) const;

		/// @brief 次に生成されるエンティティIDを取得する。
		uint32_t GetNextEntityId() const;
		/// @brief 有効なエンティティIDの一覧を取得する。
		std::vector<uint32_t> GetActiveEntityIds() const;
		/// @brief ID 一覧のコピーや整列を行わず、有効なエンティティ数を返す。
		[[nodiscard]] std::size_t GetActiveEntityCount() const noexcept { return activeEntityIds_.size(); }

		/// @brief エンティティにデフォルトコンポーネントを追加する。既に存在する場合は上書きする。
		template <typename T>
		T& AddDefaultComponent(uint32_t id) {
			auto& storage = GetComponentStorage<T>();
			storage.AddDefaultComponent(id);
			return storage.GetComponent(id);
		}

		template<class T>
		bool HasComponentStorage() const { return FindStorage<T>() != nullptr; }

		template<class T>
		bool HasComponent(uint32_t id) const {
			return GetComponentPtr<T>(id) != nullptr;
		}

		template<class T, class... Args>
		void EmplaceComponent(uint32_t id, Args&&... args) {
			GetComponentStorage<T>().AddComponent(id, T(std::forward<Args>(args)...));
		}

		// 型名の検索は一度だけ行い、エンティティの検索はプールに任せる。
		template<class T>
		T& Get(uint32_t id) {
			if (auto* value = GetComponentPtr<T>(id)) return *value;
			throw std::runtime_error("Component not found");
		}
		template<class T>
		const T& Get(uint32_t id) const {
			if (auto* value = GetComponentPtr<T>(id)) return *value;
			throw std::runtime_error("Component not found");
		}

		// 既存のゲーム側からも同じ取得処理を使う。
		template<class T>
		T& GetComponent(uint32_t id) { return Get<T>(id); }
		template<class T>
		const T& GetComponent(uint32_t id) const { return Get<T>(id); }

		template<class T>
		T* GetComponentPtr(uint32_t id) {
			auto* storage = FindStorage<T>();
			return storage && id < nextEntityId_ ? storage->GetComponentPtr(id) : nullptr;
		}
		template<class T>
		const T* GetComponentPtr(uint32_t id) const {
			const auto* storage = FindStorage<T>();
			return storage && id < nextEntityId_ ? storage->GetComponentPtr(id) : nullptr;
		}

		template<class T>
		void RemoveComponent(uint32_t id) {
			if (auto* storage = FindStorage<T>()) storage->RemoveComponent(id);
		}

		template<class T>
		ComponentStorage<T>& GetComponentStorage() {
			if (auto* storage = FindStorage<T>()) return *storage;
			throw std::runtime_error("Component storage not found");
		}
		template<class T>
		const ComponentStorage<T>& GetComponentStorage() const {
			if (auto* storage = FindStorage<T>()) return *storage;
			throw std::runtime_error("Component storage not found");
		}
		/// @brief 対象の全コンポーネントを処理する。
		template <typename T>
		void Each(const std::function<void(uint32_t, T&)>& func) {
			if (HasComponentStorage<T>()) {
				auto& storage = GetComponentStorage<T>();
				storage.Each(func);
			}
		}
		/// @brief 対象の全コンポーネントを読み取り専用で処理する。
		template <typename T>
		void Each(const std::function<void(uint32_t, const T&)>& func) const {
			if (HasComponentStorage<T>()) {
				const auto& storage = GetComponentStorage<T>();
				storage.Each(func);
			}
		}
		
		/// @brief 2つのコンポーネントストレージを取得し、両方に存在するエンティティIDに対して関数を実行する。
		template <typename T1, typename T2>
		void Each(const std::function<void(uint32_t, T1&, T2&)>& func) {
			if (HasComponentStorage<T1>() && HasComponentStorage<T2>()) {
				// 2つのコンポーネントストレージを取得する
				auto& storage1 = GetComponentStorage<T1>();
				auto& storage2 = GetComponentStorage<T2>();
				// 少ない方を基点にしてループする
				if(storage1.size() < storage2.size()) {
					storage1.Each([&](uint32_t id, T1& comp1) {
						if (storage2.HasComponent(id)) {
							T2& comp2 = storage2.GetComponent(id);
							func(id, comp1, comp2);
						}
					});
				} else {
					storage2.Each([&](uint32_t id, T2& comp2) {
						if (storage1.HasComponent(id)) {
							T1& comp1 = storage1.GetComponent(id);
							func(id, comp1, comp2);
						}
					});
				}
			}
		}
		/// @brief 2つのコンポーネントストレージを取得し、両方に存在するエンティティIDに対して関数を実行する。const版。
		template <typename T1, typename T2>
		void Each(const std::function<void(uint32_t, const T1&, const T2&)>& func) const {
			if (HasComponentStorage<T1>() && HasComponentStorage<T2>()) {
				// 2つのコンポーネントストレージを取得する
				const auto& storage1 = GetComponentStorage<T1>();
				const auto& storage2 = GetComponentStorage<T2>();
				// 少ない方を基点にしてループする
				if(storage1.size() < storage2.size()) {
					storage1.Each([&](uint32_t id, const T1& comp1) {
						if (storage2.HasComponent(id)) {
							const T2& comp2 = storage2.GetComponent(id);
							func(id, comp1, comp2);
						}
					});
				} else {
					storage2.Each([&](uint32_t id, const T2& comp2) {
						if (storage1.HasComponent(id)) {
							const T1& comp1 = storage1.GetComponent(id);
							func(id, comp1, comp2);
						}
					});
				}
			}
		}

		/// @brief エンティティIDとコンポーネント型名から、コンポーネントを追加する。既に存在する場合は上書きする。
		void AddDefaultComponent(uint32_t id, const std::string& componentTypeName);
		/// @brief エンティティIDとコンポーネント型名から、コンポーネントを削除する。
		void DeleteComponent(uint32_t id, const std::string& componentTypeName);

		/// @brief 指定のIDのエンティティに対して、指定のアーカイブでコンポーネントのリフレクションを行う。
		void ReflectionComponent(uint32_t id, Archive& ar);
		/// @brief 指定のIDのエンティティに対して、指定のコンポーネント型名のコンポーネントのリフレクションを行う。
		void ReflectionComponentByName(uint32_t entityId, const std::string& componentTypeName, QFE::Archive& archive);
	};
}
