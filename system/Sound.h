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

    void Play(SOUND_LABEL label);

    void Stop(SOUND_LABEL label);

    void Resume(SOUND_LABEL label);
};