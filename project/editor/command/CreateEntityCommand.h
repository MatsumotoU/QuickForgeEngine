#pragma once
#include "IEditorCommand.h"
#include <cstdint>
#include <optional>
#include <vector>
#include <string>
#include "math/vector/Vector3.h"

namespace QFE {
	class EntityManager;
}

namespace QFE::EDITOR {
	/// @brief エンティティを作成するコマンド
	class CreateEntityCommand : public IEditorCommand {
	public:
		enum class TextSpace { Screen, World };

		CreateEntityCommand(std::string entityName, 
			QFE::MATH::Vector3 position, EntityManager* entityManager,
			std::string modelName = {}, bool createSprite = false, bool createSkyBox = false,
			std::string spriteTextureName = {});
		CreateEntityCommand(std::string entityName, QFE::MATH::Vector3 position, EntityManager* entityManager,
			TextSpace textSpace, std::string fontName);

		/// @brief エンティティを作成する。
		void Execute() override;
		/// @brief エンティティの作成を取り消す。
		void Undo() override;

	private:
		EntityManager* entityManager_;
		uint32_t entityId_;
		std::string entityName_;
		std::string modelName_;
		std::string spriteTextureName_;
		bool createSprite_;
		bool createSkyBox_;
		QFE::MATH::Vector3 position_;
		// 通常の Entity 作成と同じコマンド履歴で、テキスト用の構成も復元する。
		std::optional<TextSpace> textSpace_;
		std::string fontName_;
	};
}
