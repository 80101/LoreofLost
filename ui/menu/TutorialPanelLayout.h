/** @file
 * @brief （概要）目標の案内表示と重ならない説明パネルの位置を選び、配置の頻繁な切り替えを抑える。
 */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

/** @brief （概要）地点案内を避ける練習パネル配置。画面左上を原点とするピクセル座標だけを扱う。 */
class TutorialPanelLayout {
public:
    struct Rect {
        float left=0,top=0,right=0,bottom=0;
        bool Contains(float x,float y) const{return x>=left&&x<right&&y>=top&&y<bottom;}
    };
    /** @brief （概要）課題変更時に配置と切り替え待ちを初期化する。 */
    void Reset(){*this=TutorialPanelLayout{};}
    Rect Current() const{return m_rect;}
    /** @brief （概要）現在の配置が安全なら維持し、重なりが続いたときだけ空いた候補へ切り替える。
     * @param goal （引数）リング・矢印・文字の画面上の合成範囲。valid=falseなら使用しない。
     * @param now （引数）一時停止を除いた課題の経過秒数。
     * @param freeze （引数）パネル操作中または一時停止中なら配置を固定する。
     * @return （戻り値）背景・文字・入力判定で共用するパネル矩形。
     * @details （詳細）メニューボタンと画面下の操作ガイド帯も避ける。全候補に重なりがある場合は
     * 重なり面積が最小の場所を使う。通常は0.15秒の待ちと12pxの余白で往復を防ぐ。 */
    Rect Update(float width,float height,float scale,const Rect& goal,bool valid,float now,bool freeze){
        const float w=650*scale,h=190*scale,x=24*scale;
        const float bottom=(std::max)(18*scale,height-120*scale-h-18*scale);
        const std::array<Rect,4> positions={Rect{x,18*scale,x+w,18*scale+h},
            Rect{width-x-w,82*scale,width-x,82*scale+h},
            Rect{x,bottom,x+w,bottom+h},Rect{width-x-w,bottom,width-x,bottom+h}};
        const Rect menu{width-164*scale,18*scale,width-18*scale,56*scale};
        const Rect guide{0,height-120*scale,width,height};
        const Rect expanded{goal.left-12*scale,goal.top-12*scale,goal.right+12*scale,goal.bottom+12*scale};
        const auto area=[](const Rect& a,const Rect& b){return (std::max)(0.f,(std::min)(a.right,b.right)-(std::max)(a.left,b.left))*
            (std::max)(0.f,(std::min)(a.bottom,b.bottom)-(std::max)(a.top,b.top));};
        const auto cost=[&](int i){return (valid ? area(positions[i],expanded) : 0.f)+
            100.f*(area(positions[i],menu)+area(positions[i],guide));};
        int best=m_index;float bestCost=cost(best);
        for(int i=0;i<4;++i)if(cost(i)<bestCost){best=i;bestCost=cost(i);}
        const float dt=m_ready ? std::clamp(now-m_time,0.f,.1f) : 0;
        m_time=now;
        if(!m_ready){if(!freeze)m_index=best;m_ready=true;m_wait=0;}
        else if(!freeze && cost(m_index)>0 && bestCost+1.f<cost(m_index)){
            m_wait+=dt;if(m_wait>=.15f){m_index=best;m_wait=0;}
        }else m_wait=0;
        m_rect=positions[m_index];return m_rect;
    }
private:
    Rect m_rect;
    bool m_ready=false;
    int m_index=0;
    float m_wait=0,m_time=0;
};
