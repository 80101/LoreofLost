/** @file
 * @brief （概要）WAVの読み込み、XAudio2の再生ボイスと音量・停止の管理。
 */
#include "Sound.h"
#include <algorithm>
#include <cmath>
#include "../../settings/GlobalAudioSettings.h"

#ifdef _XBOX //Big-Endian
#define fourccRIFF 'RIFF'
#define fourccDATA 'data'
#define fourccFMT 'fmt '
#define fourccWAVE 'WAVE'
#define fourccXWMA 'XWMA'
#define fourccDPDS 'dpds'
#endif
#ifndef _XBOX //Little-Endian
#define fourccRIFF 'FFIR'
#define fourccDATA 'atad'
#define fourccFMT ' tmf'
#define fourccWAVE 'EVAW'
#define fourccXWMA 'AMWX'
#define fourccDPDS 'sdpd'
#endif

//=============================================================================
// 初期化
//=============================================================================
HRESULT Sound::Init(SOUND_LABEL first,SOUND_LABEL end)
{
	if (first<0 || end>SOUND_LABEL_MAX || first>=end) return E_INVALIDARG;
	m_bgmOnly=first>=SOUND_LABEL_BGM_MENU; m_paused=false;
	HRESULT hr;

	HANDLE hFile;
	DWORD dwChunkSize;
	DWORD dwChunkPosition;
	DWORD filetype;


	/**** Create XAudio2 ****/
	hr = XAudio2Create(&m_pXAudio2, 0);

	if (FAILED(hr))
	{
		return hr;
	}

	/**** Create Mastering Voice ****/
	hr = m_pXAudio2->CreateMasteringVoice(&m_pMasteringVoice);

	if (FAILED(hr))
	{
		if (m_pXAudio2)
		{
			m_pXAudio2->Release();
			m_pXAudio2 = nullptr;
		}

		return hr;
	}


	/**** Initalize Sound ****/
	SetMasterVolume(m_localMasterVolume);
	for (int i = static_cast<int>(first); i < static_cast<int>(end); i++)
	{
		memset(&m_wfx[i], 0, sizeof(WAVEFORMATEXTENSIBLE));
		memset(&m_buffer[i], 0, sizeof(XAUDIO2_BUFFER));

		hFile = CreateFileA(m_param[i].filename, GENERIC_READ, FILE_SHARE_READ, NULL,
			OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			return HRESULT_FROM_WIN32(GetLastError());
		}
		if (SetFilePointer(hFile, 0, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
			return HRESULT_FROM_WIN32(GetLastError());
		}

		//check the file type, should be fourccWAVE or 'XWMA'
		FindChunk(hFile, fourccRIFF, dwChunkSize, dwChunkPosition);
		ReadChunkData(hFile, &filetype, sizeof(DWORD), dwChunkPosition);
		if (filetype != fourccWAVE)		return S_FALSE;

		FindChunk(hFile, fourccFMT, dwChunkSize, dwChunkPosition);
		ReadChunkData(hFile, &m_wfx[i], dwChunkSize, dwChunkPosition);

		//fill out the audio data buffer with the contents of the fourccDATA chunk
		FindChunk(hFile, fourccDATA, dwChunkSize, dwChunkPosition);
		m_DataBuffer[i] = new BYTE[dwChunkSize];
		ReadChunkData(hFile, m_DataBuffer[i], dwChunkSize, dwChunkPosition);

		CloseHandle(hFile);

		// 	サブミットボイスで利用するサブミットバッファの設定
		m_buffer[i].AudioBytes = dwChunkSize;
		m_buffer[i].pAudioData = m_DataBuffer[i];
		m_buffer[i].Flags = XAUDIO2_END_OF_STREAM;
		if (m_param[i].bLoop)
			m_buffer[i].LoopCount = XAUDIO2_LOOP_INFINITE;
		else
			m_buffer[i].LoopCount = 0;

		hr = m_pXAudio2->CreateSourceVoice(
			&m_pSourceVoice[i],
			&(m_wfx[i].Format)
		);

		if (FAILED(hr))
		{
			return hr;
		}
	}

	return hr;
}

//=============================================================================
// 開放処理
//=============================================================================
void Sound::Uninit(void)
{
	for (int i = 0; i < SOUND_LABEL_MAX; i++)
	{
		if (m_pSourceVoice[i])
		{
			m_pSourceVoice[i]->Stop(0);
			m_pSourceVoice[i]->FlushSourceBuffers();
			m_pSourceVoice[i]->DestroyVoice();

			m_pSourceVoice[i] = nullptr;
		}

		if (m_DataBuffer[i])
		{
			delete[] m_DataBuffer[i];
			m_DataBuffer[i] = nullptr;
		}
	}

	if (m_pMasteringVoice)
	{
		m_pMasteringVoice->DestroyVoice();
		m_pMasteringVoice = nullptr;
	}

	if (m_pXAudio2)
	{
		m_pXAudio2->Release();
		m_pXAudio2 = nullptr;
	}

}

//=============================================================================
// 再生
//=============================================================================
void Sound::Play(SOUND_LABEL label,float pitch,float volume)
{
	int index = static_cast<int>(label);

	if (index < 0 || index >= SOUND_LABEL_MAX)
	{
		return;
	}

	if (m_pXAudio2 == nullptr)
	{
		return;
	}

	IXAudio2SourceVoice*& pSV =
		m_pSourceVoice[index];

	if (pSV != nullptr)
	{
		pSV->Stop(0);
		pSV->FlushSourceBuffers();
		pSV->DestroyVoice();

		pSV = nullptr;
	}

	HRESULT hr =
		m_pXAudio2->CreateSourceVoice(
			&pSV,
			&m_wfx[index].Format
		);

	if (FAILED(hr))
	{
		return;
	}

	hr =
		pSV->SubmitSourceBuffer(
			&m_buffer[index]
		);

	if (FAILED(hr))
	{
		pSV->DestroyVoice();
		pSV = nullptr;
		return;
	}

	/** @details （詳細）音程は既定SourceVoiceの対応範囲へ制限し、不正な値は通常再生へ戻す。 */
	pSV->SetFrequencyRatio(std::isfinite(pitch) ? (std::clamp)(pitch,0.5f,2.0f) : 1.0f);
	pSV->SetVolume(std::isfinite(volume) ? (std::clamp)(volume,0.0f,1.0f) : 1.0f);
	hr = pSV->Start(0);

	if (FAILED(hr))
	{
		pSV->DestroyVoice();
		pSV = nullptr;
		return;
	}
}

/** @brief （概要）現在の音を再開・再生成せず、再生中の声の音量だけを更新する。
 * @param label （引数）音量を変更する登録済み効果音。
 * @param volume （引数）0から1の音量。非有限値は無音にする。 */
void Sound::SetVolume(SOUND_LABEL label,float volume)
{
	const int index=static_cast<int>(label);
	if (index<0 || index>=SOUND_LABEL_MAX || !m_pSourceVoice[index]) return;
	m_pSourceVoice[index]->SetVolume(std::isfinite(volume) ? (std::clamp)(volume,0.0f,1.0f) : 0.0f);
}

//=============================================================================
// 停止
//=============================================================================
void Sound::SetMasterVolume(float volume)
{
	m_localMasterVolume=std::isfinite(volume) ? (std::clamp)(volume,0.0f,1.0f) : 0.0f;
	const auto global=GlobalAudio::Get().Validated();
	if(m_pMasteringVoice)m_pMasteringVoice->SetVolume(m_localMasterVolume*(m_bgmOnly ? global.bgm : global.se));
}
void Sound::SetPaused(bool paused){if(!m_pXAudio2 || paused==m_paused)return;m_paused=paused;if(paused)m_pXAudio2->StopEngine();else m_pXAudio2->StartEngine();}

void Sound::Stop(SOUND_LABEL label)
{
	if (m_pSourceVoice[(int)label] == NULL) return;

	XAUDIO2_VOICE_STATE xa2state;
	m_pSourceVoice[(int)label]->GetState(&xa2state);
	if (xa2state.BuffersQueued)
	{
		m_pSourceVoice[(int)label]->Stop(0);
	}
}

//=============================================================================
// 一時停止
//=============================================================================
void Sound::Resume(SOUND_LABEL label)
{
	int index = static_cast<int>(label);

	if (index < 0 || index >= SOUND_LABEL_MAX)
	{
		return;
	}

	IXAudio2SourceVoice*& pSV = m_pSourceVoice[index];

	if (pSV == nullptr)
	{
		return;
	}

	pSV->Start();
}



//=============================================================================
// ユーティリティ関数群
//=============================================================================
HRESULT Sound::FindChunk(HANDLE hFile, DWORD fourcc, DWORD& dwChunkSize, DWORD& dwChunkDataPosition)
{
	HRESULT hr = S_OK;
	if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, 0, NULL, FILE_BEGIN))
		return HRESULT_FROM_WIN32(GetLastError());
	DWORD dwChunkType;
	DWORD dwChunkDataSize;
	DWORD dwRIFFDataSize = 0;
	DWORD dwFileType;
	DWORD bytesRead = 0;
	DWORD dwOffset = 0;
	while (hr == S_OK)
	{
		DWORD dwRead;
		if (0 == ReadFile(hFile, &dwChunkType, sizeof(DWORD), &dwRead, NULL))
			hr = HRESULT_FROM_WIN32(GetLastError());
		if (0 == ReadFile(hFile, &dwChunkDataSize, sizeof(DWORD), &dwRead, NULL))
			hr = HRESULT_FROM_WIN32(GetLastError());
		switch (dwChunkType)
		{
		case fourccRIFF:
			dwRIFFDataSize = dwChunkDataSize;
			dwChunkDataSize = 4;
			if (0 == ReadFile(hFile, &dwFileType, sizeof(DWORD), &dwRead, NULL))
				hr = HRESULT_FROM_WIN32(GetLastError());
			break;
		default:
			if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, dwChunkDataSize, NULL, FILE_CURRENT))
				return HRESULT_FROM_WIN32(GetLastError());
		}
		dwOffset += sizeof(DWORD) * 2;
		if (dwChunkType == fourcc)
		{
			dwChunkSize = dwChunkDataSize;
			dwChunkDataPosition = dwOffset;
			return S_OK;
		}
		dwOffset += dwChunkDataSize;
		if (bytesRead >= dwRIFFDataSize) return S_FALSE;
	}
	return S_OK;
}

HRESULT Sound::ReadChunkData(HANDLE hFile, void* buffer, DWORD buffersize, DWORD bufferoffset)
{
	HRESULT hr = S_OK;
	if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, bufferoffset, NULL, FILE_BEGIN))
		return HRESULT_FROM_WIN32(GetLastError());
	DWORD dwRead;
	if (0 == ReadFile(hFile, buffer, buffersize, &dwRead, NULL))
		hr = HRESULT_FROM_WIN32(GetLastError());
	return hr;
}
