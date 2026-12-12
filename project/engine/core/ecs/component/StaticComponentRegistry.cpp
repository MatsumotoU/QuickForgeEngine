#include "StaticComponentRegistry.h"

bool QFE::StaticComponentRegistry::Contains(const std::string& name) const {
	return storageFactories_.contains(name);
}

std::unordered_map<std::string, std::unique_ptr<QFE::IComponentStorage>> QFE::StaticComponentRegistry::CreateStorages() const {
	std::unordered_map<std::string, std::unique_ptr<IComponentStorage>> storages;
	for (const auto& [name, create] : storageFactories_) storages.emplace(name, create());
	return storages;
}
