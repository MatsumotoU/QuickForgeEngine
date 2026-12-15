#include "StandardLibrary.h"
#include "framework/application/built-in/SceneFramework.h"

QFE::SCENE::SceneInstanceHandle QFE::FRAMEWORK::CreateScene(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneDataHandle dataHandle) {
    return engine.GetSceneInterface()->CreateScene(dataHandle);
}

QFE::SCENE::SceneInstanceHandle QFE::FRAMEWORK::CreateScene(QFE::FRAMEWORK::IQuickForgeEngine& engine, const std::string& sceneName) {
    QFE::SCENE::ISceneManager* sceneManager = engine.GetSceneInterface();
    QFE::SCENE::SceneDataHandle dataHandle = sceneManager->GetSceneData(sceneName);
    return CreateScene(engine, dataHandle);
}
