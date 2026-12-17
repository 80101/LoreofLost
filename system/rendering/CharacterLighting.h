/** @file
 * @brief （概要）キャラクター専用の主光・補助光・背面光・環境光を生成し、既存の地形照明と分けてGPUへ渡す。
 */
#pragma once
#include "../core/CommonTypes.h"
#include "CShader.h"
#include <array>

/** @brief （概要）1対1のキャラクターだけに適用する三点照明。既存の地形・影用LIGHTとは分離する。 */
class CharacterLighting {
public:
    struct Settings {
        bool enabled=true;
        std::array<float,3> keyColor{1.f,.94f,.82f},fillColor{.72f,.84f,1.f},backColor{1.f,.94f,.8f},ambientColor{.8f,.9f,1.f};
        /** @details （詳細）RGB初期値は各0～1の光色、Intensityは色へ掛ける無次元倍率。
         * 1.15/0.32/0.45/0.22は主光・補助光・背面光・環境光の調整初期値で、測光による物理光量ではない。
         */
        float keyIntensity=1.15f,fillIntensity=.32f,backIntensity=.45f,ambientIntensity=.22f;
        float fillAzimuth=-35,fillElevation=25,backAzimuth=160,backElevation=35; ///< @brief （概要）カメラ側を水平0度、右側を90度とする光源側の角度。高さは度。
        /** @brief （概要）保存値の欠損は初期値で補完し、非有限値・範囲外による異常描画を防ぐ。 */
        void Sanitize();
    };
    /** @brief （概要）GPU用の16バイト境界をそろえた平行光源データ。色のwは使わない。 */
    struct alignas(16) Constants {
        Vector4 keyDirection,keyColor,fillDirection,fillColor,backDirection,backColor,ambientColor;
    };
    /** @brief （概要）描画装置なしでも検証できる照明データの生成。
     * @param keyDirection （引数）既存の影と共用する、光が進むワールド方向。
     * @param camera （引数）カメラ位置。
     * @param lookAt （引数）注視点。補助光・背面光の水平方向の基準にする。
     * @return （戻り値）RGBへ強度を反映した定数。光源方向は単位ベクトル。 */
    static Constants MakeConstants(Settings settings,Vector3 keyDirection,Vector3 camera,Vector3 lookAt);
    /** @brief （概要）専用シェーダーと定数バッファーを初期化する。失敗時は既存描画へ戻す。 */
    bool Init();
    /** @brief （概要）1フレームの照明を更新する。骨格やワールド行列は従来の描画側が設定する。 */
    void Update(const Settings& settings,Vector3 keyDirection,Vector3 camera,Vector3 lookAt);
    /** @brief （概要）キャラクターの通常描画直前に専用シェーダーとPSのb10を設定する。
     * @return （戻り値）有効かつ準備済みならtrue。falseなら呼び出し側で従来シェーダーを使う。 */
    bool Bind();
    /** @brief （概要）b10の以前の参照を復元し、シーンや後続描画へ定数を残さない。 */
    void Unbind();
private:
    CShader m_shader;
    ComPtr<ID3D11Buffer> m_buffer,m_previous;
    bool m_ready=false,m_enabled=false,m_bound=false;
};
static_assert(sizeof(CharacterLighting::Constants)==112);
