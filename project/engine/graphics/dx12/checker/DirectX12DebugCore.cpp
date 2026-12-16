#include "DirectX12DebugCore.h"

using namespace QFE::GRAPHIC;
// CMake の専用設定と移行中の Premake の条件に対応する。
#if defined(USE_DEBUGLAYER) || defined(QFE_OPTIMIZE_OFF)
DirectX12DebugCore::DirectX12DebugCore() {

	debugLayer_ = std::make_unique<DebugLayer>();
	d3dResourceLeakChecker_ = std::make_unique<D3DResourceLeakChecker>();

}
#else
DirectX12DebugCore::DirectX12DebugCore() = default;
#endif
