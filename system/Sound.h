#pragma once

#include <xaudio2.h>

enum SOUND_LABEL
{
    SOUND_LABEL_HIT = 0,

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

    void Stop(SOUND_LABEL label);

    void Resume(SOUND_LABEL label);
};
