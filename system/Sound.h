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
		{"sound/SE/BattleEnding/decision_soft.wav", false},
		{"sound/SE/BattleEnding/victory_reveal.wav", false},
		{"sound/SE/BattleEnding/victory_chime.wav", false},
		{"sound/SE/BattleEnding/defeat_reveal.wav", false},
		{"sound/SE/BattleEnding/defeat_chime.wav", false},
    };

    IXAudio2* m_pXAudio2 = nullptr;
    IXAudio2MasteringVoice* m_pMasteringVoice = nullptr;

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

    HRESULT Init();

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

    void Stop(SOUND_LABEL label);

    void Resume(SOUND_LABEL label);
};
