#pragma once
#include <memory>
#include <string>
#include <cstdint>
#include "IScene.h"
#include "noncopyable.h"
#include "../gameobject/MouseCursor.h"
#include "FieldCampaignState.h"

// 前方宣言
class IScene;

class SceneManager : NonCopyable{

	// 現在のシーンだけを保持
	static inline std::unique_ptr<IScene> m_currentScene{};
	/** @brief （概要）対戦中に更新を止めた探索フィールドを保持する。 */
	static inline std::unique_ptr<IScene> m_suspendedField{};

	// 現在のシーン名
	static inline std::string m_currentSceneName{};

	// 次に切り替えるシーン
	static inline std::string m_nextSceneName{};

	// シーン切り替え予約
	static inline bool m_sceneChangeRequested = false;

	// ゲーム全体で使用するマウスカーソル
	static std::unique_ptr<MouseCursor> m_mouseCursor;

public:
	/** @brief （概要）戦闘オブジェクトを破棄した後もリザルトで表示する確定済みの対戦結果。 */
	struct BattleResult
	{
		bool playerWon=false; ///< @brief （概要）プレイヤーが勝利したか。
		bool resourceVictory=false; ///< @brief （概要）資源5個による決着か。
		int playerHp=0,enemyHp=0,maxHp=500; ///< @brief （概要）決着時の両者のHPと最大HP。
		int playerResources=0,enemyResources=0; ///< @brief （概要）決着時の資源数。
		int playerDamage=0,enemyDamage=0; ///< @brief （概要）対戦中に与えたダメージ。
	};
	/** @brief （概要）リザルトへの受け渡しに使う値だけの記録を返す。 */
	static BattleResult& Result() { static BattleResult result; return result; }
	/** @brief （概要）シーンを作り直しても残る探索の進行状態を取得する。 */
	static FieldCampaignState& Campaign() { static FieldCampaignState state; return state; }
	// シーン変更を予約する
	static void SetCurrentScene(std::string sceneName);

	// 予約されたシーン変更を実行
	static void ApplySceneChange();

	static void Dispose();
	static void Init();
	static void Update(uint64_t deltatime);
	static void Draw(uint64_t deltatime);
	static IScene* GetCurrentScene() { return m_currentScene.get(); }

	static MouseCursor* GetMouseCursor();
};
