/** @file
 * @brief （概要）操作状態に対応するゲーム用画像カーソルの描画。
 */
#pragma once

#include <memory>
#include "../../system/rendering/CSprite.h"
#include "../../system/core/CommonTypes.h"
#include "../../gameplay/objects/GameObject.h"

class MouseCursor : public gameobject
{
public:

	// カーソルの状態
	enum class CursorType
	{
		Normal,			// 通常
		EnemyHover,		// 敵ホバー
		AttackMove		// アタックムーブ
	};

	MouseCursor()
		: gameobject(nullptr)
	{
	}

	virtual ~MouseCursor() = default;

	void init() override;
	void update(uint64_t delta) override;
	void draw(uint64_t delta) override;
	void dispose() override;

	// カーソル状態変更
	void SetCursorType(CursorType type);

	// 現在のカーソル状態取得
	CursorType GetCursorType() const
	{
		return m_cursorType;
	}

private:

	// 3種類のカーソル画像
	std::unique_ptr<CSprite> m_normalCursor;
	std::unique_ptr<CSprite> m_enemyHoverCursor;
	std::unique_ptr<CSprite> m_attackMoveCursor;

	// 現在の状態
	CursorType m_cursorType = CursorType::Normal;

	// カーソル画像サイズ
	static constexpr int CURSOR_WIDTH = 34;
	static constexpr int CURSOR_HEIGHT = 34;
};