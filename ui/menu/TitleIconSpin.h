/** @file
 * @brief （概要）弓矢の加速・等速・減速と再クリック時の停止姿勢を管理する。描画・音声には依存しない。 */
#pragma once
#include <algorithm>
#include <cmath>

namespace TitleIconAnimation {
/** @brief （概要）総回転時間に収めた加速・減速区間。各値の単位は秒。 */
struct IconSpinTiming {float duration,acceleration,deceleration;};

/** @brief （概要）加速と減速の合計が総時間を超える時だけ、両者を同じ比率で縮める。
 * @param duration （引数）一回転時間×回数。正の秒数。
 * @param acceleration （引数）開始の加速秒数。0なら省略。
 * @param deceleration （引数）終了の減速秒数。0なら省略。
 * @return （戻り値）既存設定の総時間へ収めた各区間。 */
inline IconSpinTiming MakeIconSpinTiming(float duration,float acceleration,float deceleration)
{
    const float sum=acceleration+deceleration;
    const float scale=sum>duration ? duration/sum : 1.0f;
    return {duration,acceleration*scale,deceleration*scale};
}

/** @brief （概要）停止中は加速して開始し、再クリックでは最高速度から回転時間を延長する。
 * @details （詳細）角度はラジアン、時間は秒。最初の開始姿勢を停止基準として保持する。
 * 再クリック後の設定時間より最大およそ一周分だけ延長し、逆回転せず整数周で止める。 */
class Spin {
    static constexpr double Tau=6.2831853071795864769;
    double m_time=0,m_duration=0;
    double m_originAngle=0,m_segmentAngle=0,m_endAngle=0;
    double m_topSpeed=0,m_lowSpeed=0,m_acceleration=0,m_deceleration=0;
    bool m_running=false;

    /** @brief （概要）smoothstep速度の積分を返す。引数は区間内の0～1。 */
    static double Integral(double u) {return u*u*u*(1.0-u*0.5);}

    /** @brief （概要）計画開始からの角度差を解析式で求め、フレーム数による積分誤差を避ける。
     * @details （詳細）加速終端・減速始点の速度と角度を連続にする。加減速強さ0は従来どおり等速、
     * 1では始点・終点の速度を0とする。再クリック時の速度切り替えだけは意図的に即時に行う。 */
    double Distance() const {
        const double t=(std::min)(m_time,m_duration);
        const double difference=m_topSpeed-m_lowSpeed;
        if(m_acceleration>0 && t<m_acceleration)
            return m_lowSpeed*t+difference*m_acceleration*Integral(t/m_acceleration);
        if(m_deceleration>0 && t>m_duration-m_deceleration) {
            const double elapsed=t-(m_duration-m_deceleration);
            return m_topSpeed*t-difference*(m_acceleration*0.5+
                m_deceleration*Integral(elapsed/m_deceleration));
        }
        return m_topSpeed*t-difference*m_acceleration*0.5;
    }
public:
    /** @brief （概要）設定の初期化・回転OFF時に時計と姿勢を正面へ戻す。 */
    void Reset() {*this=Spin{};}

    /** @brief （概要）停止中は通常開始し、回転中なら姿勢を保って最高速度の計画へ切り替える。
     * @param timing （引数）総時間へ収めた加速・減速区間。総時間は正値。
     * @param turns （引数）設定した整数回転数。1以上。
     * @param strength （引数）加減速の強さ。0～1。
     * @details （詳細）再クリック時の角度を停止基準にせず、最初の開始姿勢を維持する。
     * 減速距離を含む予定終点を次の整数周へ延ばし、余分な距離は等速区間へ加える。
     * 最高速度・減速時間を保つため、総時間ぴったりの停止より姿勢の一致を優先する。 */
    void Click(const IconSpinTiming& timing,int turns,float strength) {
        const double current=m_running ? m_segmentAngle+Distance() : m_endAngle;
        const bool extending=m_running;
        if(!extending) m_originAngle=current;
        // @details （詳細）周回済みの角度だけを除き、連打による値の肥大化を防ぐ。姿勢は変えない。
        double phase=std::fmod(current-m_originAngle,Tau);
        if(phase<0) phase+=Tau;
        m_segmentAngle=m_originAngle+phase;
        const double area=timing.duration-(timing.acceleration+timing.deceleration)*0.5;
        const double distance=Tau*turns;
        m_lowSpeed=distance*(1.0-strength)/timing.duration;
        m_topSpeed=m_lowSpeed+distance*strength/area;
        m_acceleration=extending ? 0.0 : timing.acceleration;
        m_deceleration=timing.deceleration;
        m_duration=timing.duration;
        if(extending) {
            const double planned=m_segmentAngle+m_topSpeed*m_duration-
                (m_topSpeed-m_lowSpeed)*m_deceleration*0.5;
            m_endAngle=m_originAngle+std::ceil((planned-m_originAngle)/Tau)*Tau;
            m_duration=(m_endAngle-m_segmentAngle+
                (m_topSpeed-m_lowSpeed)*m_deceleration*0.5)/m_topSpeed;
        } else {
            m_endAngle=m_originAngle+distance;
        }
        m_time=0;
        m_running=true;
    }

    /** @brief （概要）時計を進め、整数周の終点へ到達したら最初の開始姿勢で待機する。
     * @param seconds （引数）更新の経過秒数。負値は進めない。
     * @details （詳細）大きな時間刻みでも終点を超えて回さず、停止後の角度を周期内へ戻す。 */
    void Advance(float seconds) {
        if(!m_running) return;
        m_time+=(std::max)(0.0f,seconds);
        if(m_time>=m_duration) {
            m_time=m_duration;
            m_endAngle=m_originAngle;
            m_running=false;
        }
    }

    /** @brief （概要）描画角度をラジアンで返す。停止後も最初の開始姿勢を維持する。 */
    float Angle() const {return static_cast<float>(m_running ? m_segmentAngle+Distance() : m_endAngle);}
    /** @brief （概要）加速・等速・減速のいずれかを実行中ならtrueを返す。 */
    bool IsRunning() const {return m_running;}
};
}
