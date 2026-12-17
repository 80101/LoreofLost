/** @file
 * @brief （概要）HPの実値と表示値を分離し、変化・遅延ゲージ・強調を時間で補間する。
 */
#pragma once

#include <algorithm>
#include <cmath>

/** @brief （概要）HPゲージの緑・黄色の残量と、HP0時の破砕時間を管理する。
 *  @details （詳細）ゲーム上のHPは変更せず、描画する割合だけを時間で変化させる。
 *  画面UIと頭上のHPバーで同じタイミングを使うための小さな状態クラス。
 */
class HealthBarAnimation
{
public:
	/** @brief （概要）再戦や初回表示時に、演出を出さず現在HPへ合わせる。
	 *  @param hp （引数）現在のHP。
	 *  @param maxHP （引数）最大HP。
	 */
	void Reset(int hp, int maxHP)
	{
		m_current = Ratio(hp, maxHP);
		m_trailing = m_current;
		m_trailStart = m_current;
		m_trailTime = 0.0f;
		m_shatterTime = kShatterDuration;
		m_shatterRatio = 0.0f;
		m_initialized = true;
	}

	/** @brief （概要）HP変化を受け取り、減少した分だけ黄色を残す。
	 *  @param hp （引数）変更後のHP。
	 *  @param maxHP （引数）最大HP。
	 */
	void SetHealth(int hp, int maxHP)
	{
		const float next = Ratio(hp, maxHP);
		if (!m_initialized) { Reset(hp, maxHP); return; }
		if (next < m_current - 0.0001f)
		{
			if (next <= 0.0f)
			{
				m_shatterRatio = (std::max)(m_current, m_trailing);
				m_shatterTime = 0.0f;
				m_trailing = 0.0f;
			}
			else
			{
				m_trailing = (std::max)(m_trailing, m_current);
				m_trailStart = m_trailing;
				m_trailTime = 0.0f;
			}
		}
		else if (next > m_current + 0.0001f)
		{
			// 回復時には以前のダメージを黄色で残さない。
			m_trailing = next;
			m_trailStart = next;
			m_trailTime = 0.0f;
			m_shatterTime = kShatterDuration;
		}
		m_current = next;
	}

	/** @brief （概要）黄色の残量と破片の経過時間を進める。
	 *  @param seconds （引数）前フレームからの経過秒数。
	 */
	void Advance(float seconds)
	{
		if (!std::isfinite(seconds) || seconds <= 0.0f) return;
		const float dt = std::clamp(seconds, 0.0f, 0.1f);
		if (m_shatterTime < kShatterDuration)
			m_shatterTime = (std::min)(kShatterDuration, m_shatterTime + dt);
		if (m_trailing <= m_current) return;
		m_trailTime += dt;
		const float t = std::clamp((m_trailTime - 0.12f) / 0.48f, 0.0f, 1.0f);
		const float eased = t * t * (3.0f - 2.0f * t);
		m_trailing = m_trailStart + (m_current - m_trailStart) * eased;
	}

	/** @brief （概要）緑色で表示する現在HPの割合。 */
	float CurrentRatio() const { return m_current; }
	/** @brief （概要）黄色い残量の右端の割合。 */
	float TrailingRatio() const { return m_trailing; }
	/** @brief （概要）破砕直前に見えていたゲージの割合。 */
	float ShatterRatio() const { return m_shatterRatio; }
	/** @brief （概要）破砕中かどうか。 */
	bool IsShattering() const { return m_shatterTime < kShatterDuration; }
	/** @brief （概要）破砕アニメーションの進行率。 */
	float ShatterProgress() const { return std::clamp(m_shatterTime / kShatterDuration, 0.0f, 1.0f); }

private:
	/** @brief （概要）HPを0～1の割合に変換する。
	 *  @param hp （引数）現在HP。
	 *  @param maxHP （引数）最大HP。
	 *  @return （戻り値）描画に使う割合。
	 */
	static float Ratio(int hp, int maxHP)
	{
		return static_cast<float>(std::clamp(hp, 0, (std::max)(1, maxHP))) / (std::max)(1, maxHP);
	}
	static constexpr float kShatterDuration = 0.65f;
	float m_current = 1.0f;
	float m_trailing = 1.0f;
	float m_trailStart = 1.0f;
	float m_trailTime = 0.0f;
	float m_shatterTime = kShatterDuration;
	float m_shatterRatio = 0.0f;
	bool m_initialized = false;
};
