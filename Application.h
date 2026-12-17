/** @file
 * @brief （概要）Win32ウィンドウとメッセージ処理を管理し、ゲームの初期化・更新・描画・終了を呼び出す。
 */
#pragma once

#pragma comment(lib, "winmm.lib")

#include <Windows.h>
#include <cstdint>

/**
 * @brief （概要）ゲーム窓の寿命とWindowsメッセージループを管理する。
 * @details （詳細） このクラスはアプリケーションの初期化、終了処理、メインループを担当します。
 * 非コピーアブルなクラスとして設計 ウィンドウハンドルやインスタンスハンドルを管理します。
 */
class Application
{
public:
    /**
     * @brief （概要） デフォルトコンストラクタ。
     */
    Application() = default;

    /**
     * @brief （概要） コピーコンストラクタを削除。
     * @details （詳細） このクラスのオブジェクトのコピーは許可されていないため、コピーコンストラクタは削除されています。
     */
    Application(const Application&) = delete;

    /**
     * @brief （概要） コピー代入演算子を削除。
     * @details （詳細） このクラスのオブジェクトの代入は許可されていないため、コピー代入演算子は削除されています。
     */
    Application& operator=(const Application&) = delete;
    /**
     * @brief （概要）窓の寸法を記録し、待機用タイマーの精度を要求する。
     * @param width （引数）窓の横幅。単位はピクセル。
     * @param height （引数）窓の縦幅。単位はピクセル。
     * @details （詳細）窓の生成とメインループの開始はRunで行う。
     */
    Application(uint32_t width, uint32_t height);

    /**
     * @brief （概要）コンストラクタで要求したタイマー精度を解放する。
     */
    ~Application();

    /**
     * @brief （概要） アプリケーションを実行します.
     * @details （詳細） メインループを開始し、アプリケーションのメイン処理を実行します。
     */
    void Run();

    /**
     * @brief （概要） ウィンドウの横幅を取得します.
     * @return （戻り値） ウィンドウの横幅を返します.
     */
    static uint32_t GetWidth() {
        return m_Width;
    }
    
    /**
     * @brief （概要） ウィンドウの縦幅を取得します.
     * @return （戻り値） ウィンドウの縦幅を返します.
     */
    static uint32_t GetHeight() {
        return m_Height;
    }

    /**
     * @brief （概要） ウィンドウハンドルを取得します.
     * @return （戻り値） ウィンドウハンドルを返します.
     */
    static HWND GetWindow() {
        return m_hWnd;
    }

    /**
     * @brief （概要） インスタンスハンドルを取得します.
     * @return （戻り値） インスタンスハンドルを返します.
     */
    static HINSTANCE GetHInstance() {
        return m_hInst;
    }

private:
    static HINSTANCE   m_hInst;    ///< インスタンスハンドルです.
    static HWND        m_hWnd;     ///< ウィンドウハンドルです.
    static uint32_t    m_Width;    ///< ウィンドウの横幅です.
    static uint32_t    m_Height;   ///< ウィンドウの縦幅です.

    static bool InitApp();
    static void TermApp();
    static bool InitWnd();
    static void TermWnd();
    static void MainLoop();

    /**
     * @brief （概要） ウィンドウプロシージャ関数です.
     * @param hWnd （引数）ウィンドウハンドルです.
     * @param msg （引数）メッセージです.
     * @param wp （引数）WPARAM パラメータです.
     * @param lp （引数）LPARAM パラメータです.
     * @return （戻り値） 処理結果を返します.
     * @details （詳細） ウィンドウに送られたメッセージを処理します。
     */
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
};
