/** @file
 * @brief （概要）一時停止・入力遮断と共通音量の設定を検証するテスト。
 */
#include "../ui/menu/GameMenuState.h"
#include "../settings/GlobalAudioSettings.h"
#include <cassert>
#include <sstream>
#include <limits>
#include <iostream>

/** @brief （概要）ゲームを起動せず、停止中の時間・入力持ち越し・共通音量の保存を確認する。 */
int main(){
 for(int fps:{60,120,144}){
  GameMenuState menu;double simulation=0;
  menu.Escape();assert(menu.Paused());menu.page=GameMenuState::Page::Audio;
  for(int i=0;i<fps;++i)if(!menu.Paused())simulation+=1./fps;
  assert(simulation==0);menu.Escape();assert(menu.page==GameMenuState::Page::Main && menu.Paused());
  menu.Escape();assert(!menu.Paused());assert(menu.BlockInput(true));assert(!menu.BlockInput(false));
  for(int i=0;i<fps;++i)if(!menu.Paused())simulation+=1./fps;
  assert(simulation>.99 && simulation<1.01);
  menu.Open();menu.page=GameMenuState::Page::Controls;assert(menu.Paused());menu.Close();assert(menu.BlockInput(true));
 }
 GlobalAudioValues values{.27f,.63f};std::stringstream out;values.Write(out);const auto loaded=GlobalAudioValues::Read(out);
 assert(loaded.se==.27f && loaded.bgm==.63f);
 // @details （詳細）同じ共通倍率を全画面へ掛け、既存の個別演出の比率は保持する。
 for(float local:{.2f,.5f,.85f}){assert(local*loaded.se==local*.27f);assert(local*loaded.bgm==local*.63f);}
 const auto invalid=GlobalAudioValues{std::numeric_limits<float>::quiet_NaN(),2}.Validated();assert(invalid.se==1 && invalid.bgm==1);
 std::istringstream bad("99 .2 .3");assert(GlobalAudioValues::Read(bad).se==1);
 std::cout<<"Pause (60/120/144 fps), subpages, click-release guard and global SE/BGM settings tests passed.\n";
}
