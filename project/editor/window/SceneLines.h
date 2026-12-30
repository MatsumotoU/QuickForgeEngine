#pragma once
#include "GridPlacement.h"
#include "components/AABBColliderComponent.h"
#include "components/CameraComponent.h"
#include "components/OBBColliderComponent.h"
#include "components/SphereColliderComponent.h"
#include "components/TransformComponent.h"
#include "ecs/entity/EntityManager.h"
#include <imgui.h>
#include <array>
#include <cmath>
#include <numbers>
#include <set>

namespace QFE::EDITOR {
	/// @brief 画面外やカメラ背面の線分を透視除算の前に切り取る
	inline bool ClipSceneLine(QFE::MATH::Vector4& a, QFE::MATH::Vector4& b) {
		const auto distance = [](const QFE::MATH::Vector4& v, int plane) {
			switch (plane) {
			case 0: return v.w + v.x;
			case 1: return v.w - v.x;
			case 2: return v.w + v.y;
			case 3: return v.w - v.y;
			case 4: return v.z;
			default: return v.w - v.z;
			}
		};
		for (int plane = 0; plane < 6; ++plane) {
			const float da = distance(a, plane), db = distance(b, plane);
			if (!std::isfinite(da) || !std::isfinite(db) || (da < 0.0f && db < 0.0f)) return false;
			if (da < 0.0f) a = a + (b - a) * (da / (da - db));
			else if (db < 0.0f) b = b + (a - b) * (db / (db - da));
		}
		return a.w > 1.0e-6f && b.w > 1.0e-6f;
	}

	/// @brief グリッドと当たり判定と視錐台でシーン画像への投影方法を共有する
	struct SceneLines {
		ImDrawList& draw;
		const MATH::Matrix4x4& vp;
		ImVec2 origin, size;
		static constexpr ImU32 ColliderColor = IM_COL32(95, 245, 146, 235);
		/// @brief 当たり判定と見分けられるよう視錐台には橙色を使う
		static constexpr ImU32 CameraColor = IM_COL32(255, 183, 65, 245);

		/// @brief 視錐台内の部分だけをシーン画像上の線分に変換する
		void Draw(const MATH::Vector3& start, const MATH::Vector3& end, ImU32 color, float width = 1.5f) const {
			auto a = MATH::Vector4::EulerTransform({ start.x, start.y, start.z, 1.0f }, vp);
			auto b = MATH::Vector4::EulerTransform({ end.x, end.y, end.z, 1.0f }, vp);
			if (!ClipSceneLine(a, b)) return;
			const auto screen = [&](const MATH::Vector4& p) {
				return ImVec2(origin.x + (p.x / p.w + 1.0f) * 0.5f * size.x,
					origin.y + (1.0f - p.y / p.w) * 0.5f * size.y);
			};
			draw.AddLine(screen(a), screen(b), color, width);
		}

		/// @brief スナップと同じワールド原点を基準に配置面の格子と主軸を描く
		void DrawGrid(const GridPlacement& grid) const {
			constexpr int range = 100;
			const float extent = range * grid.spacing;
			const float height = static_cast<float>(grid.layer) * grid.spacing;
			const auto point = [&](float u, float v) -> MATH::Vector3 {
				if (grid.plane == GridPlane::XZ) return { u, height, v };
				if (grid.plane == GridPlane::XY) return { u, v, height };
				return { height, u, v };
			};
			// カメラ移動で太線の位置が変わらないよう ワールド座標の10マスごとに強調する
			for (int i = -range; i <= range; ++i) {
				if (i == 0) continue;
				const float offset = static_cast<float>(i) * grid.spacing;
				const auto color = i % 10 == 0 ? IM_COL32(170, 180, 195, 150) : IM_COL32(150, 165, 180, 75);
				Draw(point(offset, -extent), point(offset, extent), color, 1.f);
				Draw(point(-extent, offset), point(extent, offset), color, 1.f);
			}
			// 配置面を切り替えても各軸の色を固定する
			constexpr ImU32 x = IM_COL32(230, 85, 85, 220), y = IM_COL32(120, 190, 80, 220), z = IM_COL32(80, 140, 245, 220);
			Draw(point(-extent, 0), point(extent, 0), grid.plane == GridPlane::YZ ? y : x);
			Draw(point(0, -extent), point(0, extent), grid.plane == GridPlane::XY ? y : z);
		}

		/// @brief 半径をワールド単位で扱い 直交する3本の大円で球を表す
		void Sphere(const MATH::Vector3& center, float radius) const {
			if (!(radius > 0.f)) return;
			// 各球と各フレームで単位円の計算を共有する
			static const auto circle = [] {
				std::array<ImVec2, 32> points;
				for (size_t i = 0; i < points.size(); ++i) {
					const float angle = 2.f * std::numbers::pi_v<float> * static_cast<float>(i) / points.size();
					points[i] = { std::cos(angle), std::sin(angle) };
				}
				return points;
			}();
			auto previous = circle.back();
			for (const auto& point : circle) {
				const float x = previous.x * radius, y = previous.y * radius;
				const float u = point.x * radius, v = point.y * radius;
				Draw(center + MATH::Vector3{x, y, 0}, center + MATH::Vector3{u, v, 0}, ColliderColor);
				Draw(center + MATH::Vector3{x, 0, y}, center + MATH::Vector3{u, 0, v}, ColliderColor);
				Draw(center + MATH::Vector3{0, x, y}, center + MATH::Vector3{0, u, v}, ColliderColor);
				previous = point;
			}
		}

		/// @brief XYZ の各側をビットで表した頂点から箱と視錐台の12辺を重複なく描く
		void DrawEdges(const std::array<MATH::Vector3, 8>& corners, ImU32 color) const {
			for (int i = 1; i < 8; ++i) {
				for (int bit : { 1, 2, 4 }) {
					if (i & bit) Draw(corners[i], corners[i ^ bit], color);
				}
			}
		}

		/// @brief ゲーム描画と同じ画面端と姿勢を使い各カメラの透視投影範囲を示す
		void DrawCameraFrustums(const EntityManager& entities) const {
			entities.Each<SCENE::CameraComponent>([&](uint32_t id, const SCENE::CameraComponent& camera) {
				const float width = std::abs(camera.right_ - camera.left_);
				const float height = std::abs(camera.top_ - camera.bottom_);
				// インスペクタで編集中の不正な値は他のカメラの表示に影響させない
				if (!(width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height)
					&& camera.fovY_ > 0 && camera.fovY_ < std::numbers::pi_v<float>
					&& camera.nearZ_ > 0 && camera.farZ_ > camera.nearZ_ && std::isfinite(camera.farZ_))) return;
				const auto* pose = entities.GetComponentPtr<SCENE::TransformComponent>(id);
				const auto world = MATH::Matrix4x4::MakeAffineMatrix(pose ? pose->transform : camera.transform);
				// 遠面の精度を保つため逆投影せず垂直画角から半サイズを求める
				const float slope = std::tan(camera.fovY_ * 0.5f);
				const float aspect = width / height;
				std::array<MATH::Vector3, 8> corners;
				for (int i = 0; i < 8; ++i) {
					const float z = (i & 4) ? camera.farZ_ : camera.nearZ_;
					const float y = z * slope, x = y * aspect;
					corners[i] = MATH::Vector3::EulerTransform({ (i & 1) ? x : -x, (i & 2) ? y : -y, z }, world);
				}
				DrawEdges(corners, CameraColor);
			});
		}

		/// @brief 判定と同じく半サイズにスケールを掛けず OBB だけを回転する
		void Box(const MATH::EulerTransform& pose, const MATH::Vector3& half, bool oriented) const {
			const auto rotation = oriented ? MATH::Matrix4x4::MakeRotateXYZMatrix(pose.rotate)
				: MATH::Matrix4x4::MakeIdentity4x4();
			std::array<MATH::Vector3, 8> corners;
			for (int i = 0; i < 8; ++i) {
				const MATH::Vector3 offset{ (i & 1) ? half.x : -half.x, (i & 2) ? half.y : -half.y, (i & 4) ? half.z : -half.z };
				corners[i] = pose.translate + MATH::Vector3::EulerTransform(offset, rotation);
			}
			DrawEdges(corners, ColliderColor);
		}

		/// @brief 選択限定のときだけ ID を絞り込み 同一エンティティの複数形状も表示する
		void DrawColliders(const EntityManager& entities, const std::set<uint32_t>* selection) const {
			entities.Each<SCENE::SphereColliderComponent, SCENE::TransformComponent>([&](uint32_t id, const auto& sphere, const auto& pose) {
				if (!selection || selection->contains(id)) Sphere(pose.transform.translate, sphere.radius);
			});
			entities.Each<SCENE::AABBColliderComponent, SCENE::TransformComponent>([&](uint32_t id, const auto& box, const auto& pose) {
				if (!selection || selection->contains(id)) Box(pose.transform, box.halfExtents, false);
			});
			entities.Each<SCENE::OBBColliderComponent, SCENE::TransformComponent>([&](uint32_t id, const auto& box, const auto& pose) {
				if (!selection || selection->contains(id)) Box(pose.transform, box.halfExtents, true);
			});
		}
	};
}
