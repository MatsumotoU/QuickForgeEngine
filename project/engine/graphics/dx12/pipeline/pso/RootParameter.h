#pragma once
#include <string>
#include <map>

#include <d3d12.h>
#include <dxgi1_6.h>
#include <dxgidebug.h>

#include "memory/SafeVector.h"
#include "graphics/dx12/vram/descriptors/ViewTypeFlags.h"
#include "RootParameterElement.h"

namespace QFE::GRAPHIC {
	/// @brief ルートパラメータを管理するクラス
	class RootParameter final {
	public:
		/// @brief 初期化処理.引数無しで呼び出すとVSが有効なルートシグネチャを作成します.
		void Initialize(D3D12_ROOT_SIGNATURE_FLAGS flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

		/// @brief RootParameter を追加する。
		/// 種類や個数を表す小さな値は、そのまま受け取る。
		void CreateRootParameter(
			const std::string& friendlyName,
			D3D12_ROOT_PARAMETER_TYPE parameterType,
			D3D12_SHADER_VISIBILITY shaderVisibility,
			int shaderRegisterIndex);
		/// @brief DescriptorRangeを設定する
		void SetDescriptorRange(
			const std::string& friendlyName,
			D3D12_DESCRIPTOR_RANGE_TYPE rangeType,
			UINT numDescriptors, UINT baseShaderRegister);

		/// @brief RootParameterをついかします
		/// シェーダーの可視性は列挙値として受け取る。
		void CreateRootParameter(const RootParameterElement& rootParameterElement, D3D12_SHADER_VISIBILITY shaderVisibility);
		/// @brief 静的サンプラーをルートシグネチャに割り当てます
		void AssignStaticSampler(const D3D12_STATIC_SAMPLER_DESC* staticSamplerDescs, UINT size);

#ifdef QFE_OPTIMIZE_OFF
		void CheckIntegrityData();
#endif // QFE_OPTIMIZE_OFF

	public:
		D3D12_ROOT_PARAMETER* GetRootParameter(const std::string& friendlyName);
		/// @brief シェーダーリフレクションで登録された名前からルートインデックスを取得します。
		UINT GetRootParameterIndex(const std::string& friendlyName) const;
		D3D12_ROOT_SIGNATURE_DESC* GetDescriptionRootSignature();

		/// @brief 登録順にRootParameterのタイプを取得します
		std::vector< D3D12_ROOT_PARAMETER_TYPE> GetRootParameterTypes() const;
		/// @brief 登録順にRootParameterが要求するビュータイプを取得します
		std::vector<ViewTypeFlags> GetRootParameterViewTypes() const;

	private:

		std::map<std::string, D3D12_DESCRIPTOR_RANGE> descriptorRanges_; // DescriptorRangeを管理するためのマップ。friendlyNameをキーにして、対応するDescriptorRangeを保存。
		D3D12_ROOT_SIGNATURE_DESC descriptionRootSignature_;
		SafeVector<D3D12_ROOT_PARAMETER> rootParameters_;
		SafeVector<std::string> friendlyNames_; // RootParameterの名前を管理するためのベクター。friendlyNameをキーにして、対応するRootParameterを保存。
	};

}
