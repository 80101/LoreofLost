/** @file
 * @brief （概要）シーンに属するオブジェクトの姿勢と更新・描画の共通基底。
 */
#pragma once
#include <cstdint>

#include	"../../system/core/CommonTypes.h"	
#include	"../../system/math/Transform.h"
#include	"../../system/scene/IScene.h"

class gameobject {
public:
	gameobject() = delete;
	// ★ ここで基底クラスのメンバを初期化する
	explicit gameobject(IScene* currentscene)
		: m_ownerscene(currentscene){}

	virtual ~gameobject() = default;
	virtual void update(uint64_t delta) = 0;
	virtual void draw(uint64_t delta) = 0;
	virtual void init() = 0;
	virtual void dispose() = 0;

	SRT getSRT() const{
		return m_srt;
	}

	void	setSRT(const SRT& srt) {
		m_srt = srt;
	}

	virtual void	setPosition(const Vector3& pos) {
		m_srt.pos = pos;
	}

	void Destroy() { m_destroyed = true; }
	bool isDestroyed() const { return m_destroyed; }

protected:
	bool	m_destroyed = false;
	SRT		m_srt{};
	// オーナーSCENE
	IScene* m_ownerscene = nullptr;
};

