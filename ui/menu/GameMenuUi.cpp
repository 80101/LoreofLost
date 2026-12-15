/** @file
 * @brief （概要）画像を使う操作説明・設定・試合中メニューの入力と表示。
 */
/** @details （詳細）数値の表記：ImVec2と描画APIの位置・線幅・角丸は画面px（scaleが掛かる値は基準解像度からの拡縮前）。
 * IM_COL32はRGBA各0～255、UVは画像の正規化位置0～1。
 * 画像の切り出しの分母は素材の元ピクセル寸法で、色や配置の調整値と混同しない。
 */
#include "GameMenuUi.h"
#include "../common/ForestUi.h"
#include "../../settings/ControlMode.h"
#include "../../settings/GlobalAudioSettings.h"
#include "../../system/audio/MenuAudio.h"
#include "../../Application.h"
#include <string>
#include <cmath>

namespace {
const char* T(const char8_t* s){return reinterpret_cast<const char*>(s);}
constexpr ImU32 Gold=IM_COL32(241,219,165,255),Ivory=IM_COL32(234,231,212,255);
/** @brief （概要）透明余白を除いた補助パネルを9分割し、角と葉飾りを保って描く。
 * @param tex （引数）読み込み済みの枠画像。
 * @param low （引数）描画先の左上。
 * @param high （引数）描画先の右下。
 * @param uvLow （引数）透明余白を除く左上UV。
 * @param uvHigh （引数）透明余白を除く右下UV。
 * @param cornerUv （引数）元画像で維持する角のUV寸法。
 * @param corner （引数）画面上の角の寸法。
 * @param targetDraw （引数）省略時は現在のウィンドウ。練習案内では最前面を指定する。 */
void HelpPanel(const CTexture& tex,ImVec2 low,ImVec2 high,ImVec2 uvLow,ImVec2 uvHigh,ImVec2 cornerUv,float corner,ImDrawList* targetDraw=nullptr){
 const float x[]={low.x,low.x+corner,high.x-corner,high.x};
 const float y[]={low.y,low.y+corner,high.y-corner,high.y};
 const float u[]={uvLow.x,uvLow.x+cornerUv.x,uvHigh.x-cornerUv.x,uvHigh.x};
 const float v[]={uvLow.y,uvLow.y+cornerUv.y,uvHigh.y-cornerUv.y,uvHigh.y};
 for(int row=0;row<3;++row)for(int col=0;col<3;++col)
  ForestUi::Image(tex,{x[col],y[row]},{x[col+1],y[row+1]},{u[col],v[row]},{u[col+1],v[row+1]},IM_COL32_WHITE,targetDraw);
}
/** @brief （概要）説明文の左端をそろえ、指定した文字サイズを維持する。
 * @param text （引数）表示する文章。
 * @param leftCenter （引数）左端と行の中央の座標。
 * @param size （引数）文字サイズ。 */
void HelpText(const char* text,ImVec2 leftCenter,float size){
 auto* font=ImGui::GetFont();
 const auto extent=font->CalcTextSizeA(size,FLT_MAX,0,text);
 ImGui::GetWindowDrawList()->AddText(font,size,{leftCenter.x,leftCenter.y-extent.y*.5f},Ivory,text);
}
}
ImDrawList* GameMenuUi::DrawList() const {return m_drawList ? m_drawList : ImGui::GetWindowDrawList();}
void GameMenuUi::Image(const CTexture& texture,ImVec2 low,ImVec2 high,ImVec2 uvLow,ImVec2 uvHigh){
 ForestUi::Image(texture,low,high,uvLow,uvHigh,IM_COL32_WHITE,DrawList());
}
void GameMenuUi::Text(const char* text,ImVec2 center,float size,ImU32 color,float maxWidth){
 ForestUi::Text(text,center,size,color,maxWidth,DrawList());
}
void GameMenuUi::Sprite(const CTexture& tex,ImVec2 low,ImVec2 high,float x,float y,float w,float h,float tw,float th){
 Image(tex,low,high,{x/tw,y/th},{(x+w)/tw,(y+h)/th});
}
void GameMenuUi::Load(){
 wide.Load(std::string("assets/UI/Menu/help_settings_panel.png"));side.Load(std::string("assets/UI/Menu/pause_side_panel.png"));
 buttons.Load(std::string("assets/UI/Menu/menu_button_states.png"));sliders.Load(std::string("assets/UI/Menu/volume_slider_atlas.png"));icons.Load(std::string("assets/UI/Menu/menu_utility_icons.png"));
 keycap.Load(std::string("assets/UI/ControlGuide/keycap_blank.png"));mouse.Load(std::string("assets/UI/ControlGuide/mouse_buttons_atlas.png"));
 resource.Load(std::string("assets/UI/OverheadStatus/resource.png"));
 modeFrame.Load(std::string("assets/UI/Menu/HelpSections/operation_mode_frame.png"));
 victoryFrame.Load(std::string("assets/UI/Menu/HelpSections/victory_conditions_frame.png"));
 notesFrame.Load(std::string("assets/UI/Menu/HelpSections/help_notes_frame.png"));
 closeButton.Load(std::string("assets/UI/Menu/CloseButton/close_button_states.png"));
}
bool GameMenuUi::Button(const char* label,ImVec2 low,ImVec2 size,bool selected){
 if(size.x<=0 || size.y<=0)return false;
 ImGui::SetCursorScreenPos(low);
 const bool pressed=ImGui::InvisibleButton(label,size,ImGuiButtonFlags_EnableNav);
 const bool hovered=ImGui::IsItemHovered() || ImGui::IsItemFocused();
 const int state=selected ? 2 : hovered ? 1 : 0;
 const float x=(state%2 ? 917.f : 28.f),y=(state/2 ? 564.f : 176.f),w=830,h=190;
 /** @details （詳細）左右の葉と切り落とした角を横へ引き伸ばさず、中央部分だけを伸ばす。 */
 const float edge=(std::min)(size.x*.2f,size.y*100/h);
 Sprite(buttons,low,{low.x+edge,low.y+size.y},x,y,100,h,1774,887);
 Sprite(buttons,{low.x+edge,low.y},{low.x+size.x-edge,low.y+size.y},x+100,y,w-200,h,1774,887);
 Sprite(buttons,{low.x+size.x-edge,low.y},{low.x+size.x,low.y+size.y},x+w-100,y,100,h,1774,887);
 Text(label,{low.x+size.x*.5f,low.y+size.y*.5f},size.y*.42f,Gold,size.x-30);
 if(selected) Sprite(icons,{low.x+size.y*.12f,low.y+size.y*.22f},{low.x+size.y*.7f,low.y+size.y*.8f},0,512,512,512,1536,1024);
 MenuAudio::HoverItem();if(pressed)MenuAudio::Request(MenuAudio::Cue::Confirm);
 if(hovered)ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
 return pressed;
}
void GameMenuUi::Modes(ImVec2 low,float width,float scale){
 const bool easy=ControlMode::Get()==ControlMode::Mode::Easy;
 const float half=(width-16*scale)*.5f;
 if(Button(T(u8"簡単操作"),low,{half,46*scale},easy))ControlMode::Set(ControlMode::Mode::Easy);
 if(Button(T(u8"通常操作"),{low.x+half+16*scale,low.y},{half,46*scale},!easy))ControlMode::Set(ControlMode::Mode::Standard);
 /** @details （詳細）通常時の保存案内は表示せず、保存に失敗した場合だけエラーを知らせる。 */
 if(ControlMode::saveFailed)Text(T(u8"操作モードを保存できませんでした"),
  {low.x+width*.5f,low.y+65*scale},14*scale,Ivory,width);
}
void GameMenuUi::Slider(const char* label,float& value,ImVec2 low,float width,float scale){
 /** @brief （概要）BGM・SEの見出しを32px基準へ拡大し、設定項目を読み取りやすくする。
  * @details （詳細）見出しの中央を3px上げ、スライダーのつまみとの間に余白を確保する。 */
 Text(label,{low.x+width*.5f,low.y-3*scale},32*scale,Gold,width);
 const ImVec2 bar(low.x+18*scale,low.y+35*scale);const float bw=width-36*scale;
 ImGui::SetCursorScreenPos({bar.x,bar.y-15*scale});ImGui::InvisibleButton(label,{bw,40*scale},ImGuiButtonFlags_EnableNav);
 if(ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left))value=std::clamp((ImGui::GetIO().MousePos.x-bar.x)/bw,0.f,1.f);
 if(ImGui::IsItemFocused()) {if(ImGui::IsKeyPressed(ImGuiKey_LeftArrow))value=std::max(0.f,value-.02f);if(ImGui::IsKeyPressed(ImGuiKey_RightArrow))value=std::min(1.f,value+.02f);}
 const bool hot=ImGui::IsItemHovered()||ImGui::IsItemActive();
 Sprite(sliders,{bar.x,bar.y-10*scale},{bar.x+bw,bar.y+10*scale},67,210,753,72,1774,887);
 if(value>0){DrawList()->PushClipRect({bar.x,bar.y-12*scale},{bar.x+bw*value,bar.y+12*scale},true);
  Sprite(sliders,{bar.x,bar.y-7*scale},{bar.x+bw,bar.y+7*scale},965,215,737,55,1774,887);DrawList()->PopClipRect();}
 const float tx=bar.x+bw*value;
 Sprite(sliders,{tx-12*scale,bar.y-18*scale},{tx+12*scale,bar.y+18*scale},hot ? 1256.f:367.f,547,154,212,1774,887);
 const std::string percent=std::to_string(static_cast<int>(std::lround(value*100)))+"%";
 /** @brief （概要）音量の百分率を従来の1.75倍で表示し、現在値を読み取りやすくする。 */
 Text(percent.c_str(),{low.x+width*.5f,low.y+67*scale},28*scale,Ivory,width);
}
void GameMenuUi::Audio(ImVec2 low,float width,float scale){
 auto& audio=GlobalAudio::Get();
 Slider(T(u8"BGM音量"),audio.bgm,low,width,scale);
 Slider(T(u8"SE音量"),audio.se,{low.x,low.y+105*scale},width,scale);
 /** @brief （概要）保存ボタンを高さ72へ広げ、連動する文字も約1.57倍にして読みやすくする。
  * @details （詳細）保存失敗の表示も下へ移し、大きくしたボタンと重ならない余白を保つ。 */
 if(Button(T(u8"音量を保存"),{low.x,low.y+222*scale},{width,72*scale}))GlobalAudio::Save();
 if(GlobalAudio::SaveFailed())Text(T(u8"保存できませんでした"),{low.x+width*.5f,low.y+308*scale},15*scale,Gold,width);
}
bool GameMenuUi::DrawTitle(bool help,ImVec2 origin,float scale){
 m_drawList=ImGui::GetWindowDrawList();
 const auto p=[&](float x,float y){return ImVec2(origin.x+x*scale,origin.y+y*scale);};
 Image(wide,origin,p(1000,562));
 Text(T(help ? u8"操作説明／チュートリアル" : u8"設定"),p(500,60),32*scale,Gold,850*scale);
 if(help)HelpPanel(modeFrame,p(50,112),p(950,199),{25.f/2172,262.f/724},{2148.f/2172,461.f/724},{80.f/2172,60.f/724},15*scale);
 /** @brief （概要）操作モードの見出しと選択ボタンを、帯の縦中央にそろえる。
  * @details （詳細）帯の上下112～199の中央を基準とし、高さ46のボタンの左上も同じ基準から求める。 */
 constexpr float modeCenterY=(112.f+199.f)*.5f;
 Modes(p(285,modeCenterY-46.f*.5f),620*scale,scale);
 Text(T(u8"操作モード"),p(151,modeCenterY),21*scale,Gold,180*scale);
 if(help){
  HelpPanel(victoryFrame,p(45,207),p(325,425),{61.f/1402,69.f/1122},{1342.f/1402,1051.f/1122},{100.f/1402,100.f/1122},18*scale);
  /** @brief （概要）補足欄を3行へ広げ、攻撃移動・操作モードの特徴・カメラ操作を読み分けられるようにする。
   * @details （詳細）基本操作にEscを追加するため行間を整え、補足欄の上端と戻るボタンの位置は保つ。 */
  constexpr float notesOffsetY=20.f;
  HelpPanel(notesFrame,p(340,428+notesOffsetY),p(950,514+notesOffsetY),{56.f/2172,193.f/724},{2115.f/2172,527.f/724},{80.f/2172,60.f/724},12*scale);
  Text(T(u8"勝利条件"),p(185,237),23*scale,Gold);
  Text(T(u8"相手のHPを0にする"),p(185,277),20*scale,Ivory,240*scale);
  DrawList()->AddRectFilled(p(82,296),p(288,309),IM_COL32(163,41,38,255),3*scale);
  Text(T(u8"または 資源を5個集める"),p(185,339),19*scale,Ivory,240*scale);
  /** @details （詳細）元画像の透明余白を除き、従来の実際の絵柄の約3倍となる32pxで5個並べる。 */
  for(int i=0;i<5;++i){const float x=81.f+static_cast<float>(i)*44;Image(resource,p(x,371),p(x+32,403),{613.f/1536,353.f/1024},{923.f/1536,664.f/1024});}
  Text(T(u8"基本操作"),p(555,220),23*scale,Gold);
  const bool easy=ControlMode::Get()==ControlMode::Mode::Easy;
  const char* keys[]={T(u8"右"),easy ? T(u8"左") : "A", "Q","S","Esc"};
  const char* rows[]={T(u8"移動・敵や資源を指定して攻撃"),easy ? T(u8"左クリックで攻撃移動") : T(u8"A → 左クリックで攻撃移動"),T(u8"押して狙う → 離して発射"),T(u8"移動・通常攻撃を停止"),T(u8"メニューを開閉・一時停止")};
  /** @details （詳細）Escは試合中のメニュー開閉を説明する。子画面からはメニューへ戻る既存処理を維持する。 */
  for(int i=0;i<5;++i){const float y=253+i*41.f;
   if(i==0 || (i==1 && easy))Image(mouse,p(363,y-16),p(402,y+20),{i==0 ? .5f : 0.f,0},{i==0 ? 1.f : .5f,1});
   else {Image(keycap,p(363,y-16),p(402,y+20),{192.f/1254,192.f/1254},{1064.f/1254,1072.f/1254});Text(keys[i],p(382,y+2),(i==4 ? 16.f : 19.f)*scale,Gold);}
   HelpText(rows[i],p(415,y+2),18*scale);}
  Text(T(u8"間合いのコツ"),p(847,220),21*scale,Gold);
  auto* draw=DrawList();draw->AddCircle(p(805,300),32*scale,IM_COL32(124,209,167,255),40,2*scale);
  draw->AddCircle(p(898,300),32*scale,IM_COL32(235,137,115,255),40,2*scale);draw->AddLine(p(814,310),p(904,280),IM_COL32(102,205,255,255),3*scale);
  Text(T(u8"射程の端から通常攻撃"),p(851,345),17*scale,Ivory,205*scale);
  Text(T(u8"攻撃後の隙にQで反撃"),p(851,374),17*scale,Ivory,205*scale);
  /** @brief （概要）敵陣の滞在ペナルティを知らせ、理由の分からない被弾を防ぐ。
   * @details （詳細）猶予・間隔・ダメージ量は調整可能なため、固定の数値を説明へ焼き込まない。 */
  Text(T(u8"敵陣に長くいると"),p(851,409),16*scale,Gold,205*scale);
  Text(T(u8"継続ダメージを受けます"),p(851,432),16*scale,Gold,205*scale);
  /** @details （詳細）簡単操作は自動追従と常時射程表示、通常操作はAの攻撃移動待ちに射程を表示する実装とそろえる。 */
  HelpText(T(u8"攻撃移動：射程内を自動攻撃 ／ 直接指定で追跡"),p(356,447+notesOffsetY),18*scale);
  HelpText(T(easy ? u8"簡単操作：カメラ自動追従・射程を常時表示" : u8"通常操作：Aで射程表示 ／ Space：自分へ"),p(356,471+notesOffsetY),17*scale);
  HelpText(T(easy ? u8"ホイール：ズーム" : u8"画面端：カメラ移動 ／ ホイール：ズーム"),p(356,495+notesOffsetY),17*scale);
  /** @brief （概要）練習への入口を勝利条件カードと同じ幅へ広げ、大きな文字だけで分かりやすく表示する。
   * @details （詳細）文言は「チュートリアルで練習」のまま保ち、下の戻るボタンと補足欄には重ねない。 */
  if(Button(T(u8"チュートリアルで練習"),p(45,437),{280*scale,48*scale}))m_practiceRequested=true;
 }else Audio(p(300,226),590*scale,.8f*scale);
 return Button(T(u8"タイトルに戻る"),p(65,493),{210*scale,43*scale});
}
int GameMenuUi::DrawPracticeChoice(ImVec2 origin,float scale){
 m_drawList=ImGui::GetWindowDrawList();
 const auto p=[&](float x,float y){return ImVec2(origin.x+x*scale,origin.y+y*scale);};
 Image(wide,origin,p(1000,562));
 Text(T(u8"短い練習をしますか？"),p(500,60),30*scale,Gold,850*scale);
 Text(T(u8"移動・壁・陣地 → 攻撃・Q・間合い → 回復花・資源"),p(500,224),24*scale,Ivory,850*scale);
 Text(T(u8"実際の1対1ステージで練習できます。途中でスキップも可能です。"),p(500,272),19*scale,Ivory,850*scale);
 if(Button(T(u8"練習してから始める"),p(270,326),{460*scale,64*scale}))return 1;
 if(Button(T(u8"練習せず敵を選ぶ"),p(270,410),{460*scale,56*scale}))return 2;
 if(Button(T(u8"タイトルに戻る"),p(65,493),{210*scale,43*scale}))return 3;
 return 0;
}
int GameMenuUi::DrawPractice(const char* title,const char* line1,const char* line2,bool success,bool complete,ImVec2 origin,const char* successTitle){
 auto* vp=ImGui::GetMainViewport();if(!vp || vp->Size.x<=0 || vp->Size.y<=0)return 0;
 const float scale=std::min(vp->Size.x/1280.f,vp->Size.y/720.f);
 /** @details （詳細）配置元から受け取ったoriginで背景・文字・入力領域をまとめて動かす。 */
 const auto p=[&](float x,float y){return ImVec2(origin.x+x*scale,origin.y+y*scale);};
 ImGui::SetNextWindowViewport(vp->ID);ImGui::SetNextWindowPos(origin);ImGui::SetNextWindowSize({650*scale,190*scale});
 ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
 ImGui::Begin("###BattlePractice",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoScrollbar);
 /** @details （詳細）課題表示も頭上UIの後へ描き、入力はパネル内だけで受け付ける。試合中メニューはさらにこの後へ描く。 */
 m_drawList=ImGui::GetForegroundDrawList(vp);
 HelpPanel(notesFrame,origin,p(650,190),{56.f/2172,193.f/724},{2115.f/2172,527.f/724},{80.f/2172,60.f/724},16*scale,DrawList());
 /** @details （詳細）繰り返し課題の成功見出しは進行側から受け取る。未指定の1回課題は従来の表示を維持する。 */
 Text(success ? (successTitle ? successTitle : T(u8"成功！ 次の練習へ")) : title,p(325,30),25*scale,Gold,606*scale);
 Text(line1,p(325,75),21*scale,Ivory,606*scale);
 Text(line2,p(325,109),18*scale,Ivory,606*scale);
 int action=0;
 if(complete){
  if(Button(T(u8"もう一度練習"),p(36,140),{260*scale,38*scale}))action=2;
  if(Button(T(u8"敵を選んで対戦へ"),p(324,140),{290*scale,38*scale}))action=1;
 }else if(Button(T(u8"練習をスキップ"),p(412,140),{202*scale,38*scale}))action=1;
 ImGui::End();ImGui::PopStyleVar();return action;
}
bool GameMenuUi::PointerOverMenuButton() const {
 const auto* viewport=ImGui::GetMainViewport();POINT cursor{};
 if(!viewport || !GetCursorPos(&cursor) || viewport->Size.x<=0 || viewport->Size.y<=0)return false;
 const float scale=std::min(viewport->Size.x/1280.f,viewport->Size.y/720.f);
 const float left=viewport->Pos.x+viewport->Size.x-164*scale,top=viewport->Pos.y+18*scale;
 return cursor.x>=left && cursor.x<left+146*scale && cursor.y>=top && cursor.y<top+38*scale;
}
bool GameMenuUi::DrawBattle(GameMenuState& menu,bool available){
 if(!available)return false;
 auto* viewport=ImGui::GetMainViewport();if(!viewport || viewport->Size.x<=0 || viewport->Size.y<=0)return false;
 /** @brief （概要）頭上UIと同じ最前面リストへ、その後にメニュー一式を追加する。
  * @details （詳細）入力判定は従来の透明ウィンドウで行い、暗幕・パネル・画像・文字・スライダーのクリップだけを共通の最前面へ描く。 */
 m_drawList=ImGui::GetForegroundDrawList(viewport);
 const float scale=std::min(viewport->Size.x/1280.f,viewport->Size.y/720.f);
 const ImVec2 menuButtonPos(viewport->Pos.x+viewport->Size.x-164*scale,viewport->Pos.y+18*scale);
 ImGui::SetNextWindowViewport(viewport->ID);ImGui::SetNextWindowPos(menu.Paused() ? viewport->Pos : menuButtonPos);
 ImGui::SetNextWindowSize(menu.Paused() ? viewport->Size : ImVec2(146*scale,38*scale));
 ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
 ImGui::Begin("###GamePauseMenu",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoBringToFrontOnFocus|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
 if(!menu.Paused()){
  if(Button(T(u8"メニュー"),{viewport->Pos.x+viewport->Size.x-164*scale,viewport->Pos.y+18*scale},{146*scale,38*scale}))menu.Open();
  ImGui::End();ImGui::PopStyleVar();return false;
 }
 auto* draw=DrawList();draw->AddRectFilled(viewport->Pos,{viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y},IM_COL32(1,8,5,155));
 const ImVec2 origin(viewport->Pos.x+viewport->Size.x-412*scale,viewport->Pos.y+(viewport->Size.y-550*scale)*.5f);
 const auto p=[&](float x,float y){return ImVec2(origin.x+x*scale,origin.y+y*scale);};
 Image(side,origin,p(392,550));
 /** @brief （概要）メニュー見出しをパネルの横中央に戻し、閉じるボタンと縦中央をそろえる。
  * @details （詳細）見出し幅を208に制限し、右側の閉じるボタンの領域とは重ならないようにする。 */
 constexpr float menuHeaderCenterY=72.f;
 Text(T(menu.page==GameMenuState::Page::Audio ? u8"音量設定" : menu.page==GameMenuState::Page::Controls ? u8"操作モード設定" : u8"メニュー"),p(196,menuHeaderCenterY),26*scale,Gold,208*scale);
 /** @brief （概要）閉じるボタンを葉飾りから左下へ離し、40pxの枠と48pxのクリック範囲で表示する。
  * @details （詳細）通常と発光画像は枠本体の中心で位置合わせする。透明余白の違いによるホバー時のずれを防ぎ、光を描く余白も残す。 */
 ImGui::SetCursorScreenPos(p(302,menuHeaderCenterY-24));
 const bool close=ImGui::InvisibleButton("##ClosePause",{48*scale,48*scale},ImGuiButtonFlags_EnableNav);
 const bool closeHovered=ImGui::IsItemHovered() || ImGui::IsItemFocused();
 const float sourceX=closeHovered ? 932.f : 81.f;
 constexpr float closeImageHalf=760.f*40.f/594.f*.5f;
 Sprite(closeButton,p(326-closeImageHalf,menuHeaderCenterY-closeImageHalf),p(326+closeImageHalf,menuHeaderCenterY+closeImageHalf),sourceX,57,760,760,1774,887);
 /** @details （詳細）共通のホバー履歴を利用し、重なった瞬間だけ既存の選択音を予約する。閉じた時は従来の戻る音を使う。 */
 MenuAudio::HoverItem();
 if(closeHovered)ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
 if(close){menu.Close();GlobalAudio::Save();MenuAudio::Request(MenuAudio::Cue::Back);}
 bool title=false;
 if(menu.page==GameMenuState::Page::Main){
  const char* names[]={T(u8"音量設定"),T(u8"操作モード設定"),T(u8"タイトルに戻る")};
  const GameMenuState::Page pages[]={GameMenuState::Page::Audio,GameMenuState::Page::Controls,GameMenuState::Page::ConfirmTitle};
  /** @brief （概要）メニュー項目の高さを広げて文字を拡大し、左のアイコンもボタンの縦中央にそろえる。 */
  for(int i=0;i<3;++i){const float y=189+i*81.f;if(Button(names[i],p(36,y),{320*scale,68*scale}))menu.page=pages[i];Sprite(icons,p(51,y+15.5f),p(88,y+52.5f),static_cast<float>(i)*512,0,512,512,1536,1024);}
 }else if(menu.page==GameMenuState::Page::Audio)Audio(p(44,181),304*scale,.85f*scale);
 else if(menu.page==GameMenuState::Page::Controls){
  /** @brief （概要）試合中の操作モードは縦2段とし、大きな文字と選択印が重ならない幅を確保する。
   * @details （詳細）両ボタンと補足説明はパネル中央196を共通の配置基準にする。 */
  const bool easy=ControlMode::Get()==ControlMode::Mode::Easy;
  if(Button(T(u8"簡単操作"),p(40,191),{312*scale,64*scale},easy))ControlMode::Set(ControlMode::Mode::Easy);
  if(Button(T(u8"通常操作"),p(40,273),{312*scale,64*scale},!easy))ControlMode::Set(ControlMode::Mode::Standard);
  if(ControlMode::saveFailed)Text(T(u8"操作モードを保存できませんでした"),p(196,352),16*scale,Ivory,310*scale);
  const bool currentEasy=ControlMode::Get()==ControlMode::Mode::Easy;
  Text(T(currentEasy ? u8"左クリック：攻撃移動" : u8"A＋左クリック：攻撃移動"),p(196,385),21*scale,Ivory,310*scale);
  Text(T(currentEasy ? u8"カメラは自分を追従" : u8"画面端でカメラを操作"),p(196,420),21*scale,Ivory,310*scale);
 }else if(menu.page==GameMenuState::Page::ConfirmTitle){
  /** @brief （概要）終了確認の見出し・注意文・決定ボタンを拡大し、中央をそろえて十分な行間を保つ。 */
  Text(T(u8"この対戦を終了しますか？"),p(196,224),26*scale,Gold,314*scale);
  Text(T(u8"進行中の試合には戻れません"),p(196,276),20*scale,Ivory,314*scale);
  title=Button(T(u8"タイトルに戻る"),p(40,337),{312*scale,64*scale});
 }
 if(menu.Paused() && menu.page!=GameMenuState::Page::Main && Button(T(u8"戻る"),p(44,473),{150*scale,48*scale}))menu.page=GameMenuState::Page::Main;
 Text(T(u8"一時停止中　／　Escで戻る"),p(196,531),13*scale,Ivory,340*scale);
 ImGui::End();ImGui::PopStyleVar();return title;
}
