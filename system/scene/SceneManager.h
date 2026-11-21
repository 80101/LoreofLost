/** @file
 * @brief （概要）シーン切替予約・寿命管理、探索フィールドの保持と復帰。
 */
#pragma once
#include <memory>
#include <string>
#include <cstdint>
#include "IScene.h"
#include "../core/NonCopyable.h"
#include "../../ui/cursor/MouseCursor.h"
#include "../../gameplay/session/GameSession.h"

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
	/** @brief （概要）旧呼び出し元との互換窓口。同じGameSessionの値を返し、複製しない。 */
	using BattleResult=GameSession::BattleResult;
	using BattleOpponent=GameSession::BattleOpponent;
	using PracticeSession=GameSession::PracticeSession;
	static BattleResult& Result() { return GameSession::Result(); }
	static BattleOpponent& Opponent() { return GameSession::Opponent(); }
	static PracticeSession& Practice() { return GameSession::Practice(); }
	static FieldCampaignState& Campaign() { return GameSession::Campaign(); }
	static void MarkPracticeOffered() { GameSession::MarkPracticeOffered(); }
	// シーン変更を予約する
	static void SetCurrentScene(std::string sceneName);

	// 予約されたシーン変更を実行
	static void ApplySceneChange();

	static void Dispose();
	static void Init();
	static void Update(uint64_t deltatime);
	static void Draw(uint64_t deltatime);
	/** @brief （概要）描画中のシーンへ、画面への提示完了を通知する。 */
	static void OnFramePresented();
	static IScene* GetCurrentScene() { return m_currentScene.get(); }

	static MouseCursor* GetMouseCursor();
};
