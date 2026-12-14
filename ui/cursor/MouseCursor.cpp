/** @file
 * @brief （概要）操作状態に対応するゲーム用画像カーソルの描画。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "MouseCursor.h"
#include "../../system/math/Transform.h"
#include	"../../system/input/InputManager.h"

void MouseCursor::init()
{
	// 通常カーソル
	m_normalCursor = std::make_unique<CSprite>(
		CURSOR_WIDTH,
		CURSOR_HEIGHT,
		"assets/texture/MouseCursor_Normal.png"
	);

	// 敵ホバー時カーソル
	m_enemyHoverCursor = std::make_unique<CSprite>(
		CURSOR_WIDTH,
		CURSOR_HEIGHT,
		"assets/texture/MouseCursor_Hover_Enemy.png"
	);

	// アタックムーブ時カーソル
	m_attackMoveCursor = std::make_unique<CSprite>(
		CURSOR_WIDTH,
		CURSOR_HEIGHT,
		"assets/texture/MouseCursor_Attackmove.png"
	);

	// 初期状態は通常
	m_cursorType = CursorType::Normal;
}

void MouseCursor::update(uint64_t delta)
{
	// 現在はカーソルの状態を外部から変更するため、
	// ここでは特に処理しない。
}

void MouseCursor::draw(uint64_t delta)
{
	CDirectInput& input = CDirectInput::GetInstance();

	const float mouseX =
		static_cast<float>(input.GetMousePosX());

	const float mouseY =
		static_cast<float>(input.GetMousePosY());

	Vector3 cursorPos;

	// CSpriteは中心基準なので半分ずらす
	// アタックムーブだけ画像の中心をマウス位置にする
	if (m_cursorType != CursorType::AttackMove)
	{
		cursorPos = Vector3(
			mouseX + CURSOR_WIDTH * 0.5f,
			mouseY + CURSOR_HEIGHT * 0.5f,
			0.0f
		);
	}
	else
	{
		cursorPos = Vector3(
			mouseX,
			mouseY,
			0.0f
		);
	}


	SRT srt;
	srt.pos = cursorPos;
	srt.rot = Vector3(0, 0, 0);
	srt.scale = Vector3(1, 1, 1);

	Matrix4x4 world = srt.GetMatrix();

	switch (m_cursorType)
	{
	case CursorType::Normal:
		if (m_normalCursor)
		{
			m_normalCursor->CSprite::Draw(world);
		}
		break;

	case CursorType::EnemyHover:
		if (m_enemyHoverCursor)
		{
			m_enemyHoverCursor->CSprite::Draw(world);
		}
		break;

	case CursorType::AttackMove:
		if (m_attackMoveCursor)
		{
			m_attackMoveCursor->CSprite::Draw(world);
		}
		break;
	}
}

void MouseCursor::dispose()
{
	m_normalCursor.reset();
	m_enemyHoverCursor.reset();
	m_attackMoveCursor.reset();
}

void MouseCursor::SetCursorType(CursorType type)
{
	m_cursorType = type;
}