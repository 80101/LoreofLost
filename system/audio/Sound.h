/** @file
 * @brief （概要）WAVの読み込み、XAudio2の再生ボイスと音量・停止の管理。
 */
#pragma once

#include <xaudio2.h>

enum SOUND_LABEL
{
    SOUND_LABEL_HIT = 0,
	SOUND_LABEL_COUNTDOWN_3, ///< @brief （概要）秒読み「3」の金属音。
	SOUND_LABEL_COUNTDOWN_2, ///< @brief （概要）秒読み「2」の金属音。
	SOUND_LABEL_COUNTDOWN_1, ///< @brief （概要）秒読み「1」の金属音と薄い弦の響き。
	SOUND_LABEL_BATTLE_START, ///< @brief （概要）操作・AIの解禁を知らせる開戦音。
	SOUND_LABEL_DECISION_SOFT, ///< @brief （概要）勝敗確定時の控えめな共通決着音。
	SOUND_LABEL_VICTORY_REVEAL, ///< @brief （概要）勝利装飾が浮き出る上昇音。
	SOUND_LABEL_VICTORY_CHIME, ///< @brief （概要）勝利文字の登場に重ねる明るい鐘。
	SOUND_LABEL_DEFEAT_REVEAL, ///< @brief （概要）敗北装飾が浮き出る下降音。
	SOUND_LABEL_DEFEAT_CHIME, ///< @brief （概要）敗北文字の登場に重ねる低い鐘。
	SOUND_LABEL_SPACING_SUCCESS, ///< @brief （概要）プレイヤーが通常攻撃の準備中に射程から離れた成功音。
	SOUND_LABEL_GUARD_ARROW, ///< @brief （概要）無敵で通常矢を防いだ時の高く短い金属音。
	SOUND_LABEL_GUARD_Q, ///< @brief （概要）無敵でQを防いだ時の低く厚い金属音。
	SOUND_LABEL_UI_HOVER, ///< @brief （概要）メニューのホバー・キー移動。
	SOUND_LABEL_UI_CARD_SELECT, ///< @brief （概要）敵カードの選択確定。
	SOUND_LABEL_UI_CONFIRM, ///< @brief （概要）有効な決定操作。
	SOUND_LABEL_UI_BACK, ///< @brief （概要）戻る・キャンセル。
	SOUND_LABEL_UI_BOW_HOVER, ///< @brief （概要）タイトルの弓矢へカーソルが入った時の短い弦・金属音。
	SOUND_LABEL_BGM_MENU, ///< @brief （概要）タイトル・敵選択で共有するWAVのループBGM。
	SOUND_LABEL_BGM_BATTLE, ///< @brief （概要）戦闘用WAVのループBGM。
	SOUND_LABEL_BGM_RESULT_VICTORY, ///< @brief （概要）勝利リザルトのThe Restoration。
	SOUND_LABEL_BGM_RESULT_DEFEAT, ///< @brief （概要）敗北リザルトのSolace。

    SOUND_LABEL_MAX,
};

class Sound
{
private:

    struct PARAM
    {
        LPCSTR filename;
        bool bLoop;
    };

    PARAM m_param[SOUND_LABEL_MAX] =
    {
        {"sound/SE/hit.wav", false},
		/** @details （詳細）開始演出用の4音も初期化時に読み込み、秒読み中のファイル読み込みを避ける。 */
		{"sound/SE/BattleCountdown/countdown_3.wav", false},
		{"sound/SE/BattleCountdown/countdown_2.wav", false},
		{"sound/SE/BattleCountdown/countdown_1.wav", false},
		{"sound/SE/BattleCountdown/battle_start.wav", false},
		/** @details （詳細）勝敗演出用の単発音も準備時に読み込み、プレビューの連結音声は使用しない。 */
		/** @details （詳細）勝敗の5音は録音素材ベースの第2版を使用する。ラベルと再生側を維持し、保存済み音量・段階同期・暗転時の減衰を変更しない。 */
		{"sound/SE/BattleEnding/Recorded_v2/decision_soft.wav", false},
		{"sound/SE/BattleEnding/Recorded_v2/victory_reveal.wav", false},
		{"sound/SE/BattleEnding/Recorded_v2/victory_chime.wav", false},
		{"sound/SE/BattleEnding/Recorded_v2/defeat_reveal.wav", false},
		{"sound/SE/BattleEnding/Recorded_v2/defeat_chime.wav", false},
		/** @details （詳細）成功音は戦闘SEの初期読込範囲へ含め、成功発生時のファイルアクセスを避ける。 */
		{"sound/SE/BattleSpacing/Candidates/spacing_success_A_bow.wav", false},
		/** @details （詳細）防御専用音も戦闘前に読み込み、成功獲得音・ダメージ命中音と区別する。 */
		{"sound/SE/BattleGuard/invulnerable_block_arrow.wav", false},
		{"sound/SE/BattleGuard/invulnerable_block_q.wav", false},
		/** @details （詳細）共通メニュー音は録音素材ベースの第2版を使用する。ラベルと再生側を維持し、音量・優先順位・遷移時の余韻は変更しない。 */
		{"sound/SE/MenuUI/Recorded_v2/hover.wav", false},
		{"sound/SE/MenuUI/Recorded_v2/card_select.wav", false},
		{"sound/SE/MenuUI/Recorded_v2/confirm.wav", false},
		{"sound/SE/MenuUI/Recorded_v2/back.wav", false},
		{"sound/SE/Title/BowIcon/bow_icon_hover.wav", false},
		/** @details （詳細）BGMは事前変換したPCM WAVを既存ローダーで読み込み、MP3の復号をゲーム内で行わない。 */
		{"sound/BGM/ScottBuckley/sanctuary_loop.wav", true},
		{"sound/BGM/ScottBuckley/legionnaire2022_loop.wav", true},
		{"sound/BGM/ScottBuckley/Result/the_restoration.wav", true},
		{"sound/BGM/ScottBuckley/Result/solace.wav", true},
    };

    IXAudio2* m_pXAudio2 = nullptr;
    IXAudio2MasteringVoice* m_pMasteringVoice = nullptr;
    bool m_bgmOnly=false,m_paused=false; ///< @brief （概要）全体音量の適用先と、この音声装置だけの一時停止状態。
    float m_localMasterVolume=1; ///< @brief （概要）シーンのSE倍率。全画面共通音量との積を最終出力へ適用する。

    IXAudio2SourceVoice* m_pSourceVoice[SOUND_LABEL_MAX]{};

    WAVEFORMATEXTENSIBLE m_wfx[SOUND_LABEL_MAX]{};
    XAUDIO2_BUFFER m_buffer[SOUND_LABEL_MAX]{};

    BYTE* m_DataBuffer[SOUND_LABEL_MAX]{};

    HRESULT FindChunk(
        HANDLE hFile,
        DWORD fourcc,
        DWORD& dwChunkSize,
        DWORD& dwChunkDataPosition
    );

    HRESULT ReadChunkData(
        HANDLE hFile,
        void* buffer,
        DWORD buffersize,
        DWORD bufferoffset
    );

public:

    /** @brief （概要）必要な範囲のWAV素材と音声資源を初期化する。
     * @param first （引数）読み込む先頭ラベル。通常のシーンは戦闘用から開始する。
     * @param end （引数）読み込まない終端ラベル。共通メニュー音と弓矢ホバー音は共通管理だけが読み込む。
     * @return （戻り値）成功時はS_OK、失敗時はHRESULT。 */
    HRESULT Init(SOUND_LABEL first=SOUND_LABEL_HIT,SOUND_LABEL end=SOUND_LABEL_UI_HOVER);

    void Uninit();

    /** @brief （概要）既存効果音を音程・音量を変えて再生し、攻撃種別を聞き分けられるようにする。
     * @param label （引数）登録済み効果音。
     * @param pitch （引数）音程倍率。省略時は従来の1倍。
     * @param volume （引数）音量倍率。省略時は従来の1倍。 */
    void Play(SOUND_LABEL label,float pitch=1.0f,float volume=1.0f);
	/** @brief （概要）再生位置を変えずに音量だけを更新し、暗転に合わせて余韻を減衰させる。
	 * @param label （引数）登録済み効果音。
	 * @param volume （引数）音量。0から1の範囲へ制限し、不正値は0とする。 */
	void SetVolume(SOUND_LABEL label,float volume);
	/** @brief （概要）このSoundが所有する音だけに一括音量を掛け、別シーンの音声管理から分離する。
	 * @param volume （引数）0～1の倍率。不正値は無音。各音の個別音量・再生位置は維持する。 */
	void SetMasterVolume(float volume);
	/** @brief （概要）このSoundだけの再生時計を停止・再開する。BGM・メニュー音の別装置には影響しない。
	 * @param paused （引数）一時停止するならtrue。 */
	void SetPaused(bool paused);

    void Stop(SOUND_LABEL label);

    void Resume(SOUND_LABEL label);
};
