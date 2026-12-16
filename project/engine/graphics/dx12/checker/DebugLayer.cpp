#include "DebugLayer.h"

using namespace QFE::GRAPHIC;
// CMake の専用設定と移行中の Premake の条件に対応する。
#if defined(USE_DEBUGLAYER) || defined(QFE_OPTIMIZE_OFF)
DebugLayer::DebugLayer() {
	debugController_ = nullptr;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController_)))) {
		debugController_->EnableDebugLayer();
		debugController_->SetEnableGPUBasedValidation(TRUE);
		debugController_->SetEnableSynchronizedCommandQueueValidation(TRUE);
	}
}
#else
DebugLayer::DebugLayer() {}
#endif

