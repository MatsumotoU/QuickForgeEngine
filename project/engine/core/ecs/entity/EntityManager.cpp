#include "EntityManager.h"
#include "components/ObjectInfoComponent.h"
#include "components/ParentComponent.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <unordered_set>

using namespace QFE;

// 生成後は登録元の寿命に依存しない。
QFE::EntityManager::EntityManager(const StaticComponentRegistry& registry)
	: componentStorages(registry.CreateStorages()), nextEntityId_(0) {
}

void QFE::EntityManager::EndFrame() {
	// 削除予定のエンティティを削除する
    for (uint32_t id : entitiesToRemove_) {
		// 削除待ちの ID を全てのプールから取り除く。
        for(auto& [name, storage] : componentStorages) {
            storage->RemoveComponent(id);
		}
		// 有効なエンティティIDのセットから削除する
        activeEntityIds_.erase(id);
    }
    entitiesToRemove_.clear();
}

nlohmann::json QFE::EntityManager::Serialize() const {
    nlohmann::json entitiesJson;
	uint32_t saveId = 0;
    for (uint32_t entityId : activeEntityIds_) {
        entitiesJson[saveId++] = SerializeEntityComponents(entityId);
    }
    return entitiesJson;
}

nlohmann::json QFE::EntityManager::SerializeEntityComponents(uint32_t entityId) const {
	nlohmann::json result = nlohmann::json::object();
	for (const auto& [name, storage] : componentStorages) {
		if (!storage->HasComponent(entityId)) continue;
		JsonArchive archive(result[name], false);
		storage->ReflectComponent(entityId, archive);
	}
	return result;
}

void QFE::EntityManager::DeserializeEntityComponents(uint32_t entityId, const nlohmann::json& componentsJson) {
	for (const auto& [name, value] : componentsJson.items()) {
		auto* storage = FindStorage(name);
		if (!storage) continue;
		if (!storage->HasComponent(entityId)) storage->AddDefaultComponent(entityId);
		auto data = value;
		JsonArchive archive(data, true);
		storage->ReflectComponent(entityId, archive);
	}
}

nlohmann::json QFE::EntityManager::SerializeComponent(uint32_t entityId, const std::string& componentTypeName) const {
	const nlohmann::json componentsJson = SerializeEntityComponents(entityId);
	return componentsJson.at(componentTypeName);
}

std::vector<std::string> QFE::EntityManager::GetComponentTypeNames(uint32_t entityId) const {
	std::vector<std::string> componentNames;
	for (const auto& [name, storage] : componentStorages) {
		if (storage->HasComponent(entityId)) componentNames.push_back(name);
	}
	return componentNames;
}

std::vector<std::string> QFE::EntityManager::GetAllComponentTypeNames() const {
	std::vector<std::string> names;
	for (const auto& [name, storage] : componentStorages) names.push_back(name);
	return names;
}

void* QFE::EntityManager::GetComponentRaw(uint32_t entityId, const char* componentTypeName) {
	auto* storage = FindStorage(componentTypeName);
	return storage ? storage->GetRawPtr(entityId) : nullptr;
}

void QFE::EntityManager::RemoveComponent(uint32_t entityId, const char* componentTypeName) {
	if (auto* storage = FindStorage(componentTypeName)) storage->RemoveComponent(entityId);
}

void QFE::EntityManager::ResetEntity() {
    for(auto& [name, storage] : componentStorages) {
        storage->Clear();
	}
	// シーン切り替え後に ID が再利用されるため、前シーンの削除予約を持ち越さない。
	entitiesToRemove_.clear();
    activeEntityIds_.clear();
    nextEntityId_ = 0;
}

void QFE::EntityManager::InstantRemoveEntity(uint32_t id) {
	std::vector<uint32_t> entityIds{ id };
	const std::vector<uint32_t> descendants = GetDescendantEntityIds(id);
	entityIds.insert(entityIds.end(), descendants.begin(), descendants.end());

	for (const uint32_t entityId : entityIds) {
		for (auto& [name, storage] : componentStorages) {
			storage->RemoveComponent(entityId);
		}
		activeEntityIds_.erase(entityId);
	}

	entitiesToRemove_.erase(
		std::remove_if(entitiesToRemove_.begin(), entitiesToRemove_.end(),
			[&entityIds](uint32_t queuedId) {
				return std::find(entityIds.begin(), entityIds.end(), queuedId) != entityIds.end();
			}),
		entitiesToRemove_.end());
}

uint32_t QFE::EntityManager::CreateEntity() {
    uint32_t id = nextEntityId_++;
    activeEntityIds_.insert(id);
    return id;
}

bool QFE::EntityManager::ForceCreateEntity(uint32_t id) {
    if(activeEntityIds_.find(id) == activeEntityIds_.end()) {
        activeEntityIds_.insert(id);
        if (id >= nextEntityId_) {
            nextEntityId_ = id + 1;
        }
        return true;
	}
    return false;
}

void QFE::EntityManager::RemoveEntity(uint32_t id) {
	std::vector<uint32_t> entityIds{ id };
	const std::vector<uint32_t> descendants = GetDescendantEntityIds(id);
	entityIds.insert(entityIds.end(), descendants.begin(), descendants.end());

	for (const uint32_t entityId : entityIds) {
		if (std::find(entitiesToRemove_.begin(), entitiesToRemove_.end(), entityId) ==
			entitiesToRemove_.end()) {
			entitiesToRemove_.push_back(entityId);
		}
	}
}

void QFE::EntityManager::CancelEntityRemoval(uint32_t id) {
	entitiesToRemove_.erase(
		std::remove(entitiesToRemove_.begin(), entitiesToRemove_.end(), id),
		entitiesToRemove_.end());
}

std::vector<uint32_t> QFE::EntityManager::GetDescendantEntityIds(uint32_t id) const {
	std::vector<uint32_t> descendants;
	if (!IsActiveEntity(id) || !HasComponent<QFE::SCENE::ObjectInfoComponent>(id)) {
		return descendants;
	}

	const std::vector<uint32_t> activeEntityIds = GetActiveEntityIds();
	std::unordered_map<std::string, std::vector<uint32_t>> childrenByParentUuid;
	for (const uint32_t candidateId : activeEntityIds) {
		if (!HasComponent<QFE::SCENE::ParentComponent>(candidateId)) {
			continue;
		}
		const std::string& parentUuid =
			GetComponent<QFE::SCENE::ParentComponent>(candidateId).parent.uuid;
		if (!parentUuid.empty()) {
			childrenByParentUuid[parentUuid].push_back(candidateId);
		}
	}

	std::vector<uint32_t> pendingEntityIds{ id };
	std::unordered_set<uint32_t> visitedEntityIds{ id };

	for (size_t pendingIndex = 0; pendingIndex < pendingEntityIds.size(); ++pendingIndex) {
		const uint32_t parentEntityId = pendingEntityIds[pendingIndex];
		if (!HasComponent<QFE::SCENE::ObjectInfoComponent>(parentEntityId)) {
			continue;
		}
		const std::string& parentUuid =
			GetComponent<QFE::SCENE::ObjectInfoComponent>(parentEntityId).uuid;
		const auto childrenIt = childrenByParentUuid.find(parentUuid);
		if (parentUuid.empty() || childrenIt == childrenByParentUuid.end()) {
			continue;
		}

		for (const uint32_t candidateId : childrenIt->second) {
			if (visitedEntityIds.insert(candidateId).second) {
				descendants.push_back(candidateId);
				pendingEntityIds.push_back(candidateId);
			}
		}
	}

	return descendants;
}

bool QFE::EntityManager::IsActiveEntity(uint32_t id) const {
    return activeEntityIds_.find(id) != activeEntityIds_.end();
}

uint32_t QFE::EntityManager::GetNextEntityId() const {
    return nextEntityId_;
}

std::vector<uint32_t> QFE::EntityManager::GetActiveEntityIds() const {
    std::vector<uint32_t> sortedIds(activeEntityIds_.begin(), activeEntityIds_.end());
    std::sort(sortedIds.begin(), sortedIds.end());
    return sortedIds;
}

void QFE::EntityManager::AddDefaultComponent(uint32_t id, const std::string& componentTypeName) {
	if (auto* storage = FindStorage(componentTypeName)) storage->AddDefaultComponent(id);
}

void QFE::EntityManager::DeleteComponent(uint32_t id, const std::string& componentTypeName) {
	RemoveComponent(id, componentTypeName.c_str());
}

void QFE::EntityManager::ReflectionComponent(uint32_t id, Archive& ar) {
	for (auto& [name, storage] : componentStorages) {
		storage->ReflectComponent(id, ar);
    }
}

void QFE::EntityManager::ReflectionComponentByName(uint32_t entityId, const std::string& componentTypeName, QFE::Archive& archive) {
	if (auto* storage = FindStorage(componentTypeName)) storage->ReflectComponent(entityId, archive);
}
