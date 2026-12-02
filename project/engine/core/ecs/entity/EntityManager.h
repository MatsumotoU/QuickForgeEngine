#pragma once
#include "ecs/component/ComponentStorage.h"
#include <cstddef>
#include <stdexcept>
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
		std::vector<std::unique_ptr<IComponentStorage>> componentStorages;
		uint32_t nextEntityId_;
		std::unordered_set<uint32_t> activeEntityIds_;
		std::vector<uint32_t> entitiesToRemove_;

		std::weak_ptr<const QFE::StaticComponentRegistry> registry_;

		std::shared_ptr<const QFE::StaticComponentRegistry> LockRegistry() const;
		void CreateComponentStorages();

		template <typename T>
		uint32_t GetStorageIndex() const {
			return LockRegistry()->GetComponentStorageIndexForType<T>();
		}
	public:
		~EntityManager() = default;
		EntityManager(const EntityManager&) = delete;
		EntityManager& operator=(const EntityManager&) = delete;
		EntityManager(EntityManager&&) = delete;
		EntityManager& operator=(EntityManager&&) = delete;

		/// @brief 凍結済みレジストリを参照し、登録済みコンポーネントのストレージを構築する。
		explicit EntityManager(std::weak_ptr<const QFE::StaticComponentRegistry> registry);
		/// @brief レジストリの差し替え前に、登録された型のStorageを全て破棄する。
		void ReleaseComponentRegistryForReload();
		/// @brief 新しいRegistryへ接続し、空のStorageを再構築する。
		void BindComponentRegistryAfterReload(
			std::weak_ptr<const QFE::StaticComponentRegistry> registry);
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
		/// @brief 登録されているコンポーネントカテゴリの一覧を取得する。
		std::vector<std::string> GetAllComponentCategories() const;
		/// @brief 指定カテゴリに登録されているコンポーネント型名の一覧を取得する。
		std::vector<std::string> GetAllComponentTypeNames(const std::string& category) const;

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
			const uint32_t storageIndex = GetStorageIndex<T>();
			if (storageIndex == StaticComponentRegistry::InvalidStorageIndex ||
				storageIndex >= componentStorages.size()) {
				throw std::runtime_error("Component type is not registered");
			}
			auto& storage = static_cast<ComponentStorage<T>&>(*componentStorages[storageIndex]);
			storage.AddDefaultComponent(id);
			return storage.GetComponent(id);
		}
		/// @brief エンティティにコンポーネントが存在するかを判定する。
		template <typename T>
		bool HasComponentStorage() const {
			const uint32_t storageIndex = GetStorageIndex<T>();
			return storageIndex != StaticComponentRegistry::InvalidStorageIndex &&
				storageIndex < componentStorages.size() && componentStorages[storageIndex] != nullptr;
		}
		/// @brief エンティティにコンポーネントが存在するかを判定する。
		template <typename T>
		bool HasComponent(uint32_t id) const {
			if (id >= nextEntityId_) return false;
			const uint32_t storageIndex = GetStorageIndex<T>();
			if (storageIndex != StaticComponentRegistry::InvalidStorageIndex &&
				storageIndex < componentStorages.size()) {
				const auto& storage = static_cast<const ComponentStorage<T>&>(*componentStorages[storageIndex]);
				return storage.HasComponent(id);
			}
			return false;
		}
		/// @brief エンティティにコンポーネントを追加する。既に存在する場合は上書きする。
		template <typename T, typename... Args>
		void EmplaceComponent(uint32_t id, Args&&... args) {
			const uint32_t storageIndex = GetStorageIndex<T>();
			if (storageIndex == StaticComponentRegistry::InvalidStorageIndex ||
				storageIndex >= componentStorages.size()) {
				throw std::runtime_error("Component type is not registered");
			}
			auto& storage = static_cast<ComponentStorage<T>&>(*componentStorages[storageIndex]);
			storage.AddComponent(id, T(std::forward<Args>(args)...));
		}
		/// @brief エンティティIDとコンポーネント型名から、コンポーネントの参照を取得する。
		template <typename T>
		T& GetComponent(uint32_t id) {
			if (HasComponent<T>(id)) {
				auto& storage = static_cast<ComponentStorage<T>&>(*componentStorages[GetStorageIndex<T>()]);
				return storage.GetComponent(id);
			}
			throw std::runtime_error("Component not found");
		}
		template <typename T>
		const T& GetComponent(uint32_t id) const {
			if (HasComponent<T>(id)) {
				const auto& storage = static_cast<const ComponentStorage<T>&>(*componentStorages[GetStorageIndex<T>()]);
				return storage.GetComponent(id);
			}
			throw std::runtime_error("Component not found");
		}
		/// @brief エンティティIDとコンポーネント型名から、コンポーネントのポインタを取得する。
		template <typename T>
		T* GetComponentPtr(uint32_t id) {
			if (HasComponent<T>(id)) {
				auto& storage = static_cast<ComponentStorage<T>&>(*componentStorages[GetStorageIndex<T>()]);
				return storage.GetComponentPtr(id);
			}
			return nullptr;
		}
		template <typename T>
		const T* GetComponentPtr(uint32_t id) const {
			if (HasComponent<T>(id)) {
				const auto& storage = static_cast<const ComponentStorage<T>&>(*componentStorages[GetStorageIndex<T>()]);
				return storage.GetComponentPtr(id);
			}
			return nullptr;
		}
		/// @brief エンティティIDとコンポーネント型名から、コンポーネントを削除する。
		template <typename T>
		void RemoveComponent(uint32_t id) {
			const uint32_t storageIndex = GetStorageIndex<T>();
			if (storageIndex != StaticComponentRegistry::InvalidStorageIndex &&
				storageIndex < componentStorages.size()) {
				auto& storage = static_cast<ComponentStorage<T>&>(*componentStorages[storageIndex]);
				storage.RemoveComponent(id);
			}
		}
		/// @brief コンポーネントストレージを取得する。
		template <typename T>
		ComponentStorage<T>& GetComponentStorage() {
			const uint32_t storageIndex = GetStorageIndex<T>();
			if (storageIndex != StaticComponentRegistry::InvalidStorageIndex &&
				storageIndex < componentStorages.size()) {
				return static_cast<ComponentStorage<T>&>(*componentStorages[storageIndex]);
			}
			throw std::runtime_error("Component storage not found");
		}
		template <typename T>
		const ComponentStorage<T>& GetComponentStorage() const {
			const uint32_t storageIndex = GetStorageIndex<T>();
			if (storageIndex != StaticComponentRegistry::InvalidStorageIndex &&
				storageIndex < componentStorages.size()) {
				return static_cast<const ComponentStorage<T>&>(*componentStorages[storageIndex]);
			}
			throw std::runtime_error("Component storage not found");
		}
		/// @brief コンポーネントストレージを取得する。
		template <typename T>
		void Each(const std::function<void(uint32_t, T&)>& func) {
			if (HasComponentStorage<T>()) {
				auto& storage = GetComponentStorage<T>();
				storage.Each(func);
			}
		}
		/// @brief コンポーネントストレージを取得する。const版。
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
