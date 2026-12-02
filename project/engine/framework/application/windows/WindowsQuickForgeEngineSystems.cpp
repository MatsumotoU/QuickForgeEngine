#include "framework/application/WindowsQuickForgeEngineSystems.h"
// 機能をunique_ptrをつかって管理するために必要なヘッダーファイル
#include "core/module-interface/IGameWindowManager.h"
#include "core/module-interface/IGraphicEngine.h"
#include "core/module-interface/IGuiManager.h"
#include "core/module-interface/InputInterface.h"
#include "scene/SceneManager.h"
#include "audio/AudioEngine.h"

QFE::FRAMEWORK::WindowsQuickForgeEngineSystems::WindowsQuickForgeEngineSystems() = default;
QFE::FRAMEWORK::WindowsQuickForgeEngineSystems::~WindowsQuickForgeEngineSystems() = default;
