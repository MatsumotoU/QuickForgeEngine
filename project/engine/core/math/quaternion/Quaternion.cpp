/**
 * @file Quaternion.cpp
 * @brief クォータニオンの演算実装
 */

#include "Quaternion.h"
#include <cmath>

#include "math/vector/Vector3.h"
#include "math/matrix/Matrix4x4.h"

using namespace QFE::MATH;

Quaternion::Quaternion() {
	q = { 0.0f,0.0f,0.0f,0.0f };
}

Vector3 Quaternion::ImaginaryPart() const {
	Vector3 result{};
	result.x = this->q.x;
	result.y = this->q.y;
	result.z = this->q.z;
	return result;
}

float Quaternion::RealPart() const {
	return this->q.w;
}

Quaternion Quaternion::Conjugation() const {
	Quaternion result{};

	result.q.x = -this->q.x;
	result.q.y = -this->q.y;
	result.q.z = -this->q.z;
	result.q.w = this->q.w;

	return result;
}

float Quaternion::Norm() const {
	return std::sqrtf(std::powf(this->q.w, 2.0f) + std::powf(this->q.x, 2.0f) + std::powf(this->q.y, 2.0f) + std::powf(this->q.z, 2.0f));
}

Quaternion Quaternion::Normalize() const {
	Quaternion result{};
	float norm = this->Norm();
	if (norm != 0.0f) {
		result.q.x = this->q.x / norm;
		result.q.y = this->q.y / norm;
		result.q.z = this->q.z / norm;
		result.q.w = this->q.w / norm;
	}
	return result;
}

Quaternion Quaternion::Multiply(const Quaternion& lhs, const Quaternion& rhs) {
	Quaternion result{};

	Vector3 lhsImaginary = lhs.ImaginaryPart();
	Vector3 rhsImaginary = rhs.ImaginaryPart();
	// 各成分で使う外積は一度だけ求める。
	const Vector3 cross = Vector3::Cross(lhsImaginary, rhsImaginary);

	result.q.x = cross.x + lhsImaginary.x * rhs.q.w + rhsImaginary.x * lhs.q.w;
	result.q.y = cross.y + lhsImaginary.y * rhs.q.w + rhsImaginary.y * lhs.q.w;
	result.q.z = cross.z + lhsImaginary.z * rhs.q.w + rhsImaginary.z * lhs.q.w;
	result.q.w = lhs.q.w * rhs.q.w - Vector3::Dot(lhsImaginary, rhsImaginary);

	return result;
}

Quaternion Quaternion::IdentityQuaternion() {
	Quaternion result{};
	result.q.w = 1.0f;
	return result;
}

Quaternion Quaternion::ConjugationQuaternion(const Quaternion& quaternion) {
	// 静的版とメンバ版で同じ計算を使う。
	return quaternion.Conjugation();
}

float Quaternion::Norm(const Quaternion& quaternion) {
	// 静的版とメンバ版で同じ計算を使う。
	return quaternion.Norm();
}

Quaternion Quaternion::Normalize(const Quaternion& quaternion) {
	// 静的版とメンバ版で同じ計算を使う。
	return quaternion.Normalize();
}

Quaternion Quaternion::Inverse(const Quaternion& quaternion) {
	Quaternion result{};
	float norm = quaternion.Norm();
	Quaternion imaginaryQuaternion = quaternion.Conjugation();

	float powNorm = std::powf(norm, 2.0f);
	if (powNorm != 0.0f) {
		result.q.x = imaginaryQuaternion.q.x / powNorm;
		result.q.y = imaginaryQuaternion.q.y / powNorm;
		result.q.z = imaginaryQuaternion.q.z / powNorm;
		result.q.w = imaginaryQuaternion.q.w / powNorm;
	}

	return result;
}

Quaternion Quaternion::MakeRotateAxisAngleQuaternion(const Vector3& axis, float angle) {
	Quaternion result{};
	Vector3 nAxis = axis.Normalize();

	result.q.x = nAxis.x * std::sinf(angle * 0.5f);
	result.q.y = nAxis.y * std::sinf(angle * 0.5f);
	result.q.z = nAxis.z * std::sinf(angle * 0.5f);
	result.q.w = std::cosf(angle * 0.5f);

	return result;
}

/**
 * @brief クォータニオンを使用してベクトルを回転させる
 */
Vector3 Quaternion::RotateVector(const Vector3& vector, const Quaternion& quaternion) {
	// ベクトルをクォータニオンに変換（虚部のみ、実部0）
	Quaternion p;
	p.q.x = vector.x;
	p.q.y = vector.y;
	p.q.z = vector.z;
	p.q.w = 0.0f;

	// q * p
	Quaternion qp = Quaternion::Multiply(quaternion, p);
	// (q * p) に q の共役を掛ける。
	Quaternion qConj = quaternion.Conjugation();
	Quaternion rotated = Quaternion::Multiply(qp, qConj);

	// 回転後のベクトル（虚部）
	Vector3 result;
	result.x = rotated.q.x;
	result.y = rotated.q.y;
	result.z = rotated.q.z;
	return result;
}

Matrix4x4 Quaternion::MakeRotateMatrix(const Quaternion& quaternion) {
	Matrix4x4 result{};
	float x = quaternion.q.x;
	float y = quaternion.q.y;
	float z = quaternion.q.z;
	float w = quaternion.q.w;

	result.m[0][0] = std::powf(w, 2.0f) + std::powf(x, 2.0f) - std::powf(y, 2.0f) - std::powf(z, 2.0f);
	result.m[0][1] = 2.0f * (x * y + w * z);
	result.m[0][2] = 2.0f * (z * x - w * y);

	result.m[1][0] = 2.0f * (x * y - w * z);
	result.m[1][1] = std::powf(w, 2.0f) - std::powf(x, 2.0f) + std::powf(y, 2.0f) - std::powf(z, 2.0f);
	result.m[1][2] = 2.0f * (z * y + w * x);

	result.m[2][0] = 2.0f * (x * z + w * y);
	result.m[2][1] = 2.0f * (y * z - w * x);
	result.m[2][2] = std::powf(w, 2.0f) - std::powf(x, 2.0f) - std::powf(y, 2.0f) + std::powf(z, 2.0f);

	result.m[3][3] = 1.0f;

	return result;
}

Quaternion Quaternion::Slerp(const Quaternion& q1, const Quaternion& q2, float t) {
	// 既定構築されたゼロ四元数には回転がないものとする
	const auto unit = [](const Vector4& q) {
		const float length = q.Length();
		return length > 0.f ? q / length : Vector4{ 0.f, 0.f, 0.f, 1.f };
	};
	const Vector4 a = unit(q1.q);
	Vector4 b = unit(q2.q);
	float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
	// q と -q は同じ姿勢を表すので近い側の符号を選ぶ
	if (dot < 0.f) {
		b = -b;
		dot = -dot;
	}

	Quaternion result;
	if (dot > 0.9995f) {
		// 角度が微小な場合は sin による除算を避ける
		result.q = Vector4::Lerp(a, b, t).Normalize();
	} else {
		const float theta = std::acos(dot);
		result.q = (a * std::sin((1.f - t) * theta) + b * std::sin(t * theta)) / std::sin(theta);
	}
	return result;
}
