#include "RenderCommandContext.h"
#include <utility>

using namespace QFE::GRAPHIC;

void RenderCommandContext::SetCamera(
	const QFE::MATH::Matrix4x4& viewProjection, const QFE::MATH::Vector3& position) {
	currentViewProjection = viewProjection;
	cameraPosition_ = position;
	// モデルが追加された時点でバッチを作り、カメラ指定だけなら空のバッチを残さない。
	startNewBatch_ = true;
}

void RenderCommandContext::AddModel(const MeshDrawItem& item) {
	if (startNewBatch_) {
		batches_.push_back({ currentViewProjection, cameraPosition_, {} });
		startNewBatch_ = false;
	}
	batches_.back().items.push_back(item);
}

std::vector<ModelDrawBatch> RenderCommandContext::TakeBatches() {
	auto batches = std::exchange(batches_, {});
	Clear();
	return batches;
}

void RenderCommandContext::Clear() noexcept {
	// 次のフレームはカメラ指定が来るまで単位行列を使う。
	SetCamera(QFE::MATH::Matrix4x4::MakeIdentity4x4(), {});
	batches_.clear();
}
