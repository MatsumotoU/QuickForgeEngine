#pragma once

/// @namespace QFE::GRAPHIC
/// @brief 描画に使用する関数が定義されている名前空間
namespace QFE::GRAPHIC {
	/// @brief Frameworks が描画 API に依存せず利用するグラフィックモジュールの契約。
	class IGraphicEngine {
	public:
		virtual ~IGraphicEngine() = default;
	};
}
