/** @file
 * @brief （概要）既存JSONと見た目設定の読込・保存。
 * @details （詳細）設定値の所有者はBattleSceneのまま、処理の担当ファイルを分離する。 */
/** @details （詳細）保存処理の数値：各キーのclamp範囲は読込時の補正範囲、既定値は欠落・不正値の復旧用。
 * setprecisionは出力小数桁数、0/1は保存用のフラグ。
 * 配列の人物・部品番号は既存JSONの対応であり、順番を変えると別の設定として復元される。
 */
#include "../system/core/FrameRate.h"
#include "../system/platform/RuntimePaths.h"
#include "../system/audio/BgmManager.h"
#include "GlobalAudioSettings.h"
#include "../system/audio/MenuAudio.h"
#include "ControlMode.h"
#include "../gameplay/ai/AiTacticalEvaluator.h"
#include    <memory>
#include	<string>
#include	<array>
#include	<cstdint>
#include	<cfloat>
#include	<filesystem>
#include	<string_view>
#include	<utility>
#include	<vector>
#include	<cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iterator>
#include	"../scene/BattleScene.h"
#include	"../system/rendering/CShader.h"
#include	"../system/resources/MeshManager.h"
#include	"../system/rendering/CStaticMesh.h"
#include	"../system/rendering/CStaticMeshRenderer.h"
#include	"../system/rendering/Renderer.h"
#include	"../system/math/Transform.h"
#include	"../system/rendering/C3DShape.h"
#include	"../system/rendering/LineDrawer.h"
#include	"../system/core/CommonTypes.h"
#include	"../system/rendering/PlaneDrawer.h"
#include	"../system/imgui/imgui.h"
#include	"../system/compatibility/DebugUI.h"
#include	"../system/rendering/CPlane.h"
#include	"../system/collision/Collision.h"
#include	"../gameplay/characters/Player.h"
#include	"../gameplay/world/Field.h"
#include	"../gameplay/world/Wall.h"
#include	"../system/core/RandomEngine.h"
#include	"../system/rendering/SphereDrawer.h"
#include    "../system/rendering/CylinderDrawer.h"
#include    "../system/rendering/ConeDrawer.h"
#include    "../system/rendering/BoxDrawer.h"
#include    "../system/rendering/CapsuleDrawer.h"
#include	"../system/input/InputManager.h"
#include	"../system/scene/SceneManager.h"
#include    "../system/math/Utility.h"
#include <algorithm>
#include "../gameplay/battle/MatchCombatRules.h"
#include "../gameplay/ai/AiStateMachine.h"
#include "../ui/common/ForestUi.h"

#include "BattleSettingsDetail.h"

bool BattleScene::LoadSpacingSettings()
{
	std::ifstream input(RuntimePaths::Settings("spacing_match_settings.json"), std::ios::binary);
	if (!input) return false;
	const std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
	/** @details （詳細）旧JSONにキーがない場合は現在の初期値を保ち、他の保存済み調整値には触れない。 */
	auto& countdown=m_spacingSettings.countdown;
	ReadJsonFloat(json,"battleSeVolume",m_spacingSettings.seVolume);
	m_spacingSettings.seVolume=std::isfinite(m_spacingSettings.seVolume) ? std::clamp(m_spacingSettings.seVolume,0.f,1.f) : 1.f;
	ReadJsonFloat(json,"battleCountdownX",countdown.countdownX);
	ReadJsonFloat(json,"battleCountdownY",countdown.countdownY);
	ReadJsonFloat(json,"battleCountdownScale",countdown.countdownScale);
	ReadJsonFloat(json,"battleStartX",countdown.startX);
	ReadJsonFloat(json,"battleStartY",countdown.startY);
	ReadJsonFloat(json,"battleStartScale",countdown.startScale);
	ReadJsonFloat(json,"battleCountdownDigitPopStrength",countdown.digitPopStrength);
	ReadJsonFloat(json,"battleCountdownLightStrength",countdown.countdownLightStrength);
	ReadJsonFloat(json,"battleStartLightStrength",countdown.startLightStrength);
	ReadJsonFloat(json,"battleCountdownVolume",countdown.countdownVolume);
	ReadJsonFloat(json,"battleStartVolume",countdown.startVolume);
	countdown=countdown.Validated();
	/** @details （詳細）成功演出はキー欠落時に従来値を保つ。実行中の待ち時間や成功記録は保存しない。 */
	auto& success=m_spacingSettings.spacingSuccess;
	const auto readSuccessFlag=[&](const char* key,bool& value){float raw=value ? 1.f : 0.f;if(ReadJsonFloat(json,key,raw) && std::isfinite(raw))value=raw>=.5f;};
	readSuccessFlag("spacingSuccessEnabled",success.enabled);
	readSuccessFlag("spacingSuccessRingEnabled",success.ringEnabled);
	readSuccessFlag("spacingSuccessTextEnabled",success.textEnabled);
	readSuccessFlag("spacingSuccessSoundEnabled",success.soundEnabled);
	readSuccessFlag("spacingSuccessSlowEnabled",success.slowEnabled);
	readSuccessFlag("spacingSuccessDesaturationEnabled",success.desaturationEnabled);
	ReadJsonFloat(json,"spacingSuccessBasicInterval",success.basicInterval);
	ReadJsonFloat(json,"spacingSuccessEmphasisInterval",success.emphasisInterval);
	ReadJsonFloat(json,"spacingSuccessRingScale",success.ringScale);
	ReadJsonFloat(json,"spacingSuccessRingStrength",success.ringStrength);
	ReadJsonFloat(json,"spacingSuccessRingSeconds",success.ringSeconds);
	ReadJsonFloat(json,"spacingSuccessTextX",success.textX);
	ReadJsonFloat(json,"spacingSuccessTextY",success.textY);
	ReadJsonFloat(json,"spacingSuccessTextSize",success.textSize);
	ReadJsonFloat(json,"spacingSuccessTextSeconds",success.textSeconds);
	ReadJsonFloat(json,"spacingSuccessVolume",success.volume);
	ReadJsonFloat(json,"spacingSuccessSlowScale",success.slowScale);
	ReadJsonFloat(json,"spacingSuccessHoldSeconds",success.holdSeconds);
	ReadJsonFloat(json,"spacingSuccessRecoverySeconds",success.recoverySeconds);
	ReadJsonFloat(json,"spacingSuccessDesaturation",success.desaturation);
	success=success.Validated();
	/** @details （詳細）ボーナスは演出設定と別のキーに保存し、旧ファイルでは推奨初期値を使用する。 */
	auto& bonus=m_spacingSettings.spacingBonus;
	readSuccessFlag("spacingBonusInvulnerabilityEnabled",bonus.invulnerabilityEnabled);
	readSuccessFlag("spacingBonusFastAttackEnabled",bonus.fastAttackEnabled);
	readSuccessFlag("spacingBonusGuardMembraneEnabled",bonus.guardMembraneEnabled);
	readSuccessFlag("spacingBonusGuardSparksEnabled",bonus.guardSparksEnabled);
	readSuccessFlag("spacingBonusInvulnerabilityRingEnabled",bonus.invulnerabilityRingEnabled);
	/** @details （詳細）通常矢・Qと膜・火花のキーを分離する。旧JSONにない値は従来の寸法・濃さ・時間を保つ。 */
	for(int side=0;side<2;++side) {
		auto& appearance=bonus.guardAppearance[side];
		const std::string prefix=side==0 ? "spacingBonusGuardArrow" : "spacingBonusGuardQ";
		ReadJsonFloat(json,(prefix+"MembraneScale").c_str(),appearance.membrane.scale);
		ReadJsonFloat(json,(prefix+"MembraneOpacity").c_str(),appearance.membrane.opacity);
		ReadJsonFloat(json,(prefix+"MembraneSeconds").c_str(),appearance.membrane.seconds);
		ReadJsonFloat(json,(prefix+"SparksScale").c_str(),appearance.sparks.scale);
		ReadJsonFloat(json,(prefix+"SparksOpacity").c_str(),appearance.sparks.opacity);
		ReadJsonFloat(json,(prefix+"SparksSeconds").c_str(),appearance.sparks.seconds);
	}
	ReadJsonFloat(json,"spacingBonusInvulnerabilitySeconds",bonus.invulnerabilitySeconds);
	ReadJsonFloat(json,"spacingBonusAttackMultiplier",bonus.attackMultiplier);
	ReadJsonFloat(json,"spacingBonusAttackSeconds",bonus.attackSeconds);
	bonus=bonus.Validated();
	/** @details （詳細）新しい項目のない旧設定では、従来の勝敗演出の見た目と時間を保つ。 */
	for (int side=0;side<2;++side)
	{
		auto& settings=m_spacingSettings.battleEnding[side];
		const std::string prefix=side==0 ? "battleEndingVictory" : "battleEndingDefeat";
		ReadJsonFloat(json,(prefix+"BlurStrength").c_str(),settings.blurStrength);
		ReadJsonFloat(json,(prefix+"PopScale").c_str(),settings.popScale);
		ReadJsonFloat(json,(prefix+"EnterSeconds").c_str(),settings.enterSeconds);
		ReadJsonFloat(json,(prefix+"HoldSeconds").c_str(),settings.holdSeconds);
		ReadJsonFloat(json,(prefix+"ExitSeconds").c_str(),settings.exitSeconds);
		ReadJsonFloat(json,(prefix+"Volume").c_str(),settings.volume);
		settings=settings.Validated(side==0);
	}
	/** @details （詳細）操作方式別の配置を復元する。欠落項目・非有限値は既定値を保つ。 */
	for (int mode=0;mode<2;++mode)
	{
		auto& layout=m_spacingSettings.controlGuides[mode];
		const std::string prefix="controlGuide"+std::to_string(mode);
		const auto read=[&](const std::string& suffix,float& value,float low,float high)
		{
			float saved=value;
			if (ReadJsonFloat(json,(prefix+suffix).c_str(),saved) && std::isfinite(saved)) value=std::clamp(saved,low,high);
		};
		const auto flag=[&](const std::string& suffix,bool& value)
		{
			float saved=value ? 1.f : 0.f;
			read(suffix,saved,0,1); value=saved>=0.5f;
		};
		flag("Visible",layout.visible);
		read("X",layout.offset.x,-2000,2000); read("Y",layout.offset.y,-2000,2000);
		read("Scale",layout.scale,0.25f,2.5f);
		flag("BackgroundVisible",layout.backgroundVisible);
		read("BackgroundX",layout.backgroundOffset.x,-2000,2000); read("BackgroundY",layout.backgroundOffset.y,-2000,2000);
		read("BackgroundWidth",layout.backgroundSize.x,0.1f,4); read("BackgroundHeight",layout.backgroundSize.y,0.1f,4);
		for (int i=0;i<4;++i)
		{
			auto& part=layout.parts[i];
			const std::string key="Part"+std::to_string(i);
			flag(key+"Visible",part.visible);
			read(key+"X",part.offset.x,-2000,2000); read(key+"Y",part.offset.y,-2000,2000);
			read(key+"Scale",part.scale,0.25f,3);
			/** @details （詳細）旧配置は共通補正として残し、新しい個別補正がなければ見た目を維持する。 */
			read(key+"IconX",part.iconOffset.x,-2000,2000); read(key+"IconY",part.iconOffset.y,-2000,2000);
			read(key+"IconScale",part.iconScale,0.25f,3);
			read(key+"TextX",part.textOffset.x,-2000,2000); read(key+"TextY",part.textOffset.y,-2000,2000);
			read(key+"TextScale",part.textScale,0.25f,3);
			read(key+"PlusScale",part.plusScale,0.25f,4);
			/** @details （詳細）個別位置のない旧設定では補正ゼロを保ち、従来の並びと共通位置を引き継ぐ。 */
			read(key+"AKeyX",part.aKeyOffset.x,-2000,2000); read(key+"AKeyY",part.aKeyOffset.y,-2000,2000);
			read(key+"PlusX",part.plusOffset.x,-2000,2000); read(key+"PlusY",part.plusOffset.y,-2000,2000);
			read(key+"LeftMouseX",part.leftMouseOffset.x,-2000,2000); read(key+"LeftMouseY",part.leftMouseOffset.y,-2000,2000);
		}
	}
	/** @details （詳細）項目のない旧設定は既定値を保ち、保存値は有限値と有効範囲を確認する。 */
	for (int side=0;side<2;++side)
	{
		auto& layout=m_spacingSettings.overheadLayout[side];
		const std::string key="overheadLayout"+std::to_string(side);
		float x=0,y=0,origin=0,bounds=0;
		if (ReadJsonFloat(json,(key+"X").c_str(),x) && std::isfinite(x)) layout.offset.x=std::clamp(x,-1000.0f,1000.0f);
		if (ReadJsonFloat(json,(key+"Y").c_str(),y) && std::isfinite(y)) layout.offset.y=std::clamp(y,-1000.0f,1000.0f);
		if (ReadJsonFloat(json,(key+"Origin").c_str(),origin) && std::isfinite(origin)) layout.showOrigin=origin>=0.5f;
		if (ReadJsonFloat(json,(key+"Bounds").c_str(),bounds) && std::isfinite(bounds)) layout.showBounds=bounds>=0.5f;
	}
	for (int side=0;side<2;++side) for (int part=0;part<4;++part)
	{
		auto& item=m_spacingSettings.overhead[side][part];
		const std::string key="overhead"+std::to_string(side)+"Part"+std::to_string(part);
		float visible=item.visible ? 1.0f : 0.0f;
		if (ReadJsonFloat(json,(key+"Visible").c_str(),visible) && std::isfinite(visible)) item.visible=visible>=0.5f;
		const auto read=[&](const char* suffix,float& value,float fallback,float low,float high)
		{
			float saved=value;
			if (ReadJsonFloat(json,(key+suffix).c_str(),saved)) value=std::isfinite(saved) ? std::clamp(saved,low,high) : fallback;
		};
		read("X",item.offset.x,0,-1000,1000); read("Y",item.offset.y,0,-1000,1000);
		read("Scale",item.scale,1,0.25f,3);
		/** @details （詳細）旧設定は縦横とも1倍。背景金枠だけで使用する値を独立して復元する。 */
		if (part==3) { read("WidthScale",item.frameSize.x,1,0.1f,5); read("HeightScale",item.frameSize.y,1,0.1f,5); }
	}
	for (std::size_t i = 0; i < m_spacingSettings.overlay.size(); ++i)
	{
		auto& line = m_spacingSettings.overlay[i];
		const std::string base = std::string("overlay_") + kOverlaySettingNames[i];
		ReadJsonString(json, base + "_text", line.text);
		for (int channel = 0; channel < 4; ++channel)
		{
			const std::string key = base + "_" + "rgba"[channel];
			ReadJsonFloat(json, key.c_str(), line.color[channel]);
			line.color[channel] = std::clamp(line.color[channel], 0.0f, 1.0f);
		}
	}
	float value = 0.0f;
	if (ReadJsonFloat(json, "showTerritoryRing", value)) m_spacingSettings.showTerritoryRing = value >= 0.5f;
	if (ReadJsonFloat(json, "showTerritoryEdgeWarning", value)) m_spacingSettings.showTerritoryEdgeWarning = value >= 0.5f;
	ReadJsonFloat(json, "territoryWarningR", m_spacingSettings.territoryWarningColor[0]);
	ReadJsonFloat(json, "territoryWarningG", m_spacingSettings.territoryWarningColor[1]);
	ReadJsonFloat(json, "territoryWarningB", m_spacingSettings.territoryWarningColor[2]);
	ReadJsonFloat(json, "territoryEdgeR", m_spacingSettings.territoryEdgeColor[0]);
	ReadJsonFloat(json, "territoryEdgeG", m_spacingSettings.territoryEdgeColor[1]);
	ReadJsonFloat(json, "territoryEdgeB", m_spacingSettings.territoryEdgeColor[2]);
	ReadJsonFloat(json, "territoryRingOpacity", m_spacingSettings.territoryRingOpacity);
	ReadJsonFloat(json, "territoryEdgeOpacity", m_spacingSettings.territoryEdgeOpacity);
	for (int channel = 0; channel < 3; ++channel)
	{
		m_spacingSettings.territoryWarningColor[channel] = std::clamp(m_spacingSettings.territoryWarningColor[channel], 0.0f, 1.0f);
		m_spacingSettings.territoryEdgeColor[channel] = std::clamp(m_spacingSettings.territoryEdgeColor[channel], 0.0f, 1.0f);
	}
	m_spacingSettings.territoryRingOpacity = std::clamp(m_spacingSettings.territoryRingOpacity, 0.0f, 1.0f);
	m_spacingSettings.territoryEdgeOpacity = std::clamp(m_spacingSettings.territoryEdgeOpacity, 0.0f, 1.0f);
	/** @details （詳細）古い保存データに影の項目がなければ既定値を使う。 */
	if (ReadJsonFloat(json, "showDepthShadow", value)) m_spacingSettings.showDepthShadow = value >= 0.5f;
	if (ReadJsonFloat(json, "showFootShadow", value)) m_spacingSettings.showFootShadow = value >= 0.5f;
	const auto readShadowFloat = [&](const char* key, float& setting, float minimum, float maximum)
	{
		float loaded = setting;
		if (ReadJsonFloat(json, key, loaded) && std::isfinite(loaded))
			setting = std::clamp(loaded, minimum, maximum);
	};
	readShadowFloat("depthShadowOpacity", m_spacingSettings.depthShadowOpacity, 0.0f, 1.0f);
	readShadowFloat("minimumCameraZoom", m_spacingSettings.minimumCameraZoom, 0.1f, 1.0f);
	/** @details （詳細）未保存の旧設定では初期位置を使い、数値が壊れている場合も既定値を維持する。 */
	readShadowFloat("playerGaugeOffsetX", m_spacingSettings.playerGaugeOffset.x, -50.0f, 50.0f);
	readShadowFloat("playerGaugeOffsetY", m_spacingSettings.playerGaugeOffset.y, -50.0f, 50.0f);
	readShadowFloat("enemyGaugeOffsetX", m_spacingSettings.enemyGaugeOffset.x, -50.0f, 50.0f);
	readShadowFloat("enemyGaugeOffsetY", m_spacingSettings.enemyGaugeOffset.y, -50.0f, 50.0f);
	readShadowFloat("playerGaugeWidth", m_spacingSettings.playerGaugeScale.x, 0.05f, 1.5f);
	readShadowFloat("playerGaugeHeight", m_spacingSettings.playerGaugeScale.y, 0.05f, 1.5f);
	readShadowFloat("enemyGaugeWidth", m_spacingSettings.enemyGaugeScale.x, 0.05f, 1.5f);
	readShadowFloat("enemyGaugeHeight", m_spacingSettings.enemyGaugeScale.y, 0.05f, 1.5f);
	readShadowFloat("depthShadowScale", m_spacingSettings.depthShadowScale, 0.5f, 2.0f);
	readShadowFloat("footShadowOpacity", m_spacingSettings.footShadowOpacity, 0.0f, 1.0f);
	readShadowFloat("footShadowRadius", m_spacingSettings.footShadowRadius, 1.0f, 60.0f);
	readShadowFloat("shadowLightAzimuth", m_spacingSettings.shadowLightAzimuth, -180.0f, 180.0f);
	readShadowFloat("shadowLightElevation", m_spacingSettings.shadowLightElevation, 20.0f, 90.0f);
    /** @details （詳細）三点照明の未保存項目は初期値を使い、既存キーや調整値は上書きしない。 */
    auto& character=m_spacingSettings.characterLighting;
    if(ReadJsonFloat(json,"characterLightingEnabled",value)&&std::isfinite(value))character.enabled=value>=.5f;
    readShadowFloat("characterLightingKeyIntensity",character.keyIntensity,0.0f,3.0f);
    readShadowFloat("characterLightingFillIntensity",character.fillIntensity,0.0f,2.0f);
    readShadowFloat("characterLightingBackIntensity",character.backIntensity,0.0f,2.0f);
    readShadowFloat("characterLightingAmbientIntensity",character.ambientIntensity,0.0f,1.0f);
    readShadowFloat("characterLightingFillAzimuth",character.fillAzimuth,-180.0f,180.0f);
    readShadowFloat("characterLightingFillElevation",character.fillElevation,-80.0f,89.0f);
    readShadowFloat("characterLightingBackAzimuth",character.backAzimuth,-180.0f,180.0f);
    readShadowFloat("characterLightingBackElevation",character.backElevation,-80.0f,89.0f);
    for(int i=0;i<3;++i)readShadowFloat(("characterLightingKeyColor"+std::to_string(i)).c_str(),character.keyColor[i],0.f,1.f);
    for(int i=0;i<3;++i)readShadowFloat(("characterLightingFillColor"+std::to_string(i)).c_str(),character.fillColor[i],0.f,1.f);
    for(int i=0;i<3;++i)readShadowFloat(("characterLightingBackColor"+std::to_string(i)).c_str(),character.backColor[i],0.f,1.f);
    for(int i=0;i<3;++i)readShadowFloat(("characterLightingAmbientColor"+std::to_string(i)).c_str(),character.ambientColor[i],0.f,1.f);
    character.Sanitize();

	/** @details （詳細）未保存の旧設定では現在のアリーナ背景を初期値として使う。 */
	if (ReadJsonFloat(json, "arenaShowForest", value)) m_spacingSettings.arenaBackdrop.showForest = value >= 0.5f;
	if (ReadJsonFloat(json, "arenaShowShadow", value)) m_spacingSettings.arenaBackdrop.showShadow = value >= 0.5f;
	if (ReadJsonFloat(json, "arenaShowMist", value)) m_spacingSettings.arenaBackdrop.showMist = value >= 0.5f;
	readShadowFloat("arenaForestBrightness", m_spacingSettings.arenaBackdrop.brightness, 0.0f, 2.0f);
	readShadowFloat("arenaForestScale", m_spacingSettings.arenaBackdrop.forestScale, 0.25f, 4.0f);
	readShadowFloat("arenaShadowOpacity", m_spacingSettings.arenaBackdrop.shadowOpacity, 0.0f, 1.0f);
	readShadowFloat("arenaMistDensity", m_spacingSettings.arenaBackdrop.mistDensity, 0.0f, 2.0f);
	readShadowFloat("arenaSlopeHeight", m_spacingSettings.arenaSlopeHeight, 1.0f, 150.0f);
	readShadowFloat("arenaSlopeWidth", m_spacingSettings.arenaSlopeWidth, 40.0f, 400.0f);
	ReadJsonFloat(json, "hudScale", m_spacingSettings.hudScale);
	m_spacingSettings.hudScale = std::clamp(m_spacingSettings.hudScale, 0.5f, 1.25f);
	const auto readHudOffset = [&](const char* key, float& offset)
	{
		ReadJsonFloat(json, key, offset);
		offset = std::clamp(offset, -100.0f, 100.0f);
	};
	readHudOffset("hudPlayerOffsetX", m_spacingSettings.hudPlayerOffsetX);
	readHudOffset("hudPlayerOffsetY", m_spacingSettings.hudPlayerOffsetY);
	readHudOffset("hudEnemyOffsetX", m_spacingSettings.hudEnemyOffsetX);
	readHudOffset("hudEnemyOffsetY", m_spacingSettings.hudEnemyOffsetY);
	/** @details （詳細）以前の設定ファイルにQ表示の項目がない時は初期値を使う。 */
	readHudOffset("qHudOffsetX", m_spacingSettings.qHudOffsetX);
	readHudOffset("qHudOffsetY", m_spacingSettings.qHudOffsetY);
	float savedQHudScale = m_spacingSettings.qHudScale;
	if (ReadJsonFloat(json, "qHudScale", savedQHudScale) && std::isfinite(savedQHudScale))
		m_spacingSettings.qHudScale = std::clamp(savedQHudScale, 0.5f, 2.0f);
	/** @details （詳細）旧形式のHP設定は新しい初期値500に移行する。 */
	if (ReadJsonFloat(json, "hp", value)) m_spacingSettings.hp = static_cast<int>(value <= 20 ? 500 : value);
	ReadJsonFloat(json, "playerMoveSpeed", m_spacingSettings.playerMoveSpeed);
	ReadJsonFloat(json, "enemyMoveSpeed", m_spacingSettings.enemyMoveSpeed);
	ReadJsonFloat(json, "autoProjectileSpeed", m_spacingSettings.autoProjectileSpeed);
	ReadJsonFloat(json, "autoArrowModelScale", m_spacingSettings.autoArrowModelScale);
	ReadJsonFloat(json, "autoProjectileHitRadius", m_spacingSettings.autoProjectileHitRadius);
	ReadJsonFloat(json, "autoArrowGlowScale", m_spacingSettings.autoArrowGlowScale);
	ReadJsonFloat(json, "autoArrowGlowIntensity", m_spacingSettings.autoArrowGlowIntensity);
	if (ReadJsonFloat(json, "showAutoArrowPreview", value)) m_spacingSettings.showAutoArrowPreview = value >= 0.5f;
	/** @brief （概要）保存された矢の生成位置を読む。古い設定に項目がなければ既定値を使う。 */
	const auto readSpawnOffset = [&](const char* prefix, Vector3& offset)
	{
		const std::string base(prefix);
		ReadJsonFloat(json, (base + "X").c_str(), offset.x);
		ReadJsonFloat(json, (base + "Y").c_str(), offset.y);
		ReadJsonFloat(json, (base + "Z").c_str(), offset.z);
		for (float* axis : { &offset.x, &offset.y, &offset.z })
			*axis = std::isfinite(*axis) ? std::clamp(*axis, -200.0f, 200.0f) : 0.0f;
	};
	readSpawnOffset("playerAutoSpawn", m_spacingSettings.playerAutoSpawnOffset);
	readSpawnOffset("enemyAutoSpawn", m_spacingSettings.enemyAutoSpawnOffset);
	readSpawnOffset("playerQSpawn", m_spacingSettings.playerQSpawnOffset);
	readSpawnOffset("enemyQSpawn", m_spacingSettings.enemyQSpawnOffset);
	ReadJsonFloat(json, "playerAutoAimHeight", m_spacingSettings.playerAutoAimHeight);
	ReadJsonFloat(json, "enemyAutoAimHeight", m_spacingSettings.enemyAutoAimHeight);
	ReadJsonFloat(json, "attackRange", m_spacingSettings.attackRange);
	/** @details （詳細）旧設定に項目がない場合は、構造体に定義した既定値を保持する。 */
	ReadJsonFloat(json, "playerRangeOpacity", m_spacingSettings.playerRangeOpacity);
	ReadJsonFloat(json, "enemyRangeOpacity", m_spacingSettings.enemyRangeOpacity);
	ReadJsonFloat(json, "rangeFillOpacity", m_spacingSettings.rangeFillOpacity);
	ReadJsonFloat(json, "rangeFillSeconds", m_spacingSettings.rangeFillSeconds);
	ReadJsonFloat(json, "enemyRangeHighlight", m_spacingSettings.enemyRangeHighlight);
	/** @details （詳細）旧設定に回転項目がなければ、プレイヤー25秒・敵35秒の初期値を使う。 */
	for (std::size_t side=0;side<m_spacingSettings.rangeRotation.size();++side)
	{
		auto& rotation=m_spacingSettings.rangeRotation[side];
		const std::string prefix=side==0 ? "playerRangeRotation" : "enemyRangeRotation";
		float enabled=rotation.enabled ? 1.0f : 0.0f,clockwise=rotation.clockwise ? 1.0f : 0.0f;
		if (ReadJsonFloat(json,(prefix+"Enabled").c_str(),enabled) && std::isfinite(enabled)) rotation.enabled=enabled>=0.5f;
		if (ReadJsonFloat(json,(prefix+"Clockwise").c_str(),clockwise) && std::isfinite(clockwise)) rotation.clockwise=clockwise>=0.5f;
		ReadJsonFloat(json,(prefix+"Seconds").c_str(),rotation.seconds);
		rotation.seconds=std::isfinite(rotation.seconds) ? std::clamp(rotation.seconds,5.0f,120.0f) : (side==0 ? 25.0f : 35.0f);
	}
	ReadJsonFloat(json, "playerHitRadiusScale", m_spacingSettings.playerHitRadiusScale);
	ReadJsonFloat(json, "enemyHitRadiusScale", m_spacingSettings.enemyHitRadiusScale);
	ReadJsonFloat(json, "playerHitAxisLength", m_spacingSettings.playerHitAxisLength);
	ReadJsonFloat(json, "enemyHitAxisLength", m_spacingSettings.enemyHitAxisLength);
	ReadJsonFloat(json, "playerHitOffsetY", m_spacingSettings.playerHitOffsetY);
	ReadJsonFloat(json, "enemyHitOffsetY", m_spacingSettings.enemyHitOffsetY);
	if (ReadJsonFloat(json, "showPlayerHitCapsule", value)) m_drawPlayerBS = value >= 0.5f;
	if (ReadJsonFloat(json, "showEnemyHitCapsule", value)) m_drawEnemyBS = value >= 0.5f;
	ReadJsonFloat(json, "attackCycle", m_spacingSettings.attackCycle);
	m_spacingSettings.enemyAttackCycle = m_spacingSettings.attackCycle;
	ReadJsonFloat(json, "enemyAttackCycle", m_spacingSettings.enemyAttackCycle);
	ReadJsonFloat(json, "enemyTerritoryAttackCycle", m_spacingSettings.enemyTerritoryAttackCycle);
	float legacyPrepare = 0.12f;
	float legacyCommit = 0.08f;
	float legacyRecovery = 0.20f;
	ReadJsonFloat(json, "attackPrepare", legacyPrepare);
	ReadJsonFloat(json, "attackCommit", legacyCommit);
	ReadJsonFloat(json, "attackRecovery", legacyRecovery);
	const AttackPhaseRatio legacyRatio{legacyPrepare, legacyCommit, legacyRecovery};
	const bool playerRatiosSaved =
		ReadJsonFloat(json, "playerAttackPrepareRatio", m_spacingSettings.playerAttackPhases.prepare) &&
		ReadJsonFloat(json, "playerAttackCommitRatio", m_spacingSettings.playerAttackPhases.commit) &&
		ReadJsonFloat(json, "playerAttackRecoveryRatio", m_spacingSettings.playerAttackPhases.recovery);
	const bool enemyRatiosSaved =
		ReadJsonFloat(json, "enemyAttackPrepareRatio", m_spacingSettings.enemyAttackPhases.prepare) &&
		ReadJsonFloat(json, "enemyAttackCommitRatio", m_spacingSettings.enemyAttackPhases.commit) &&
		ReadJsonFloat(json, "enemyAttackRecoveryRatio", m_spacingSettings.enemyAttackPhases.recovery);
	if (!playerRatiosSaved) m_spacingSettings.playerAttackPhases = legacyRatio;
	if (!enemyRatiosSaved) m_spacingSettings.enemyAttackPhases = legacyRatio;
	NormalizeAttackPhaseRatio(m_spacingSettings.playerAttackPhases);
	NormalizeAttackPhaseRatio(m_spacingSettings.enemyAttackPhases);
	ReadJsonFloat(json, "aiReaction", m_spacingSettings.aiReaction);
	ReadJsonFloat(json, "aiCommitment", m_spacingSettings.aiCommitment);
	if (ReadJsonFloat(json, "aiStyle", value)) m_spacingSettings.aiStyle = static_cast<int>(value);
	if (ReadJsonFloat(json, "aiController", value) && std::isfinite(value) && value >= 0 && value <= 2 && std::floor(value) == value)
		m_spacingSettings.aiController = 0;
	if (ReadJsonFloat(json, "aiPersonality", value) && std::isfinite(value) && value >= 0 && value <= 2 && std::floor(value) == value)
		m_spacingSettings.aiPersonality = static_cast<int>(value);
	ReadJsonFloat(json, "aiPersonalityTolerance", m_spacingSettings.aiPersonalityTolerance);
	m_spacingSettings.aiPersonalityTolerance = AiPersonalitySelector::ClampTolerance(m_spacingSettings.aiPersonalityTolerance);
	/** @details （詳細）古い保存データに個性項目がなければ初期設定を維持する。優先順位は全個性分を独立して復元する。 */
	for (std::size_t type = 0; type < m_spacingSettings.aiPersonalityProfiles.size(); ++type)
	{
		auto& profile = m_spacingSettings.aiPersonalityProfiles[type];
		for (std::size_t rank = 0; rank < profile.priorities.size(); ++rank)
		{
			const std::string key = "aiPersonality" + std::to_string(type) + "Priority" + std::to_string(rank);
			if (ReadJsonFloat(json, key.c_str(), value) && std::isfinite(value) && value >= 0 &&
				value < static_cast<int>(AiPersonalitySelector::Criterion::Count) && std::floor(value) == value)
				profile.priorities[rank] = static_cast<AiPersonalitySelector::Criterion>(static_cast<int>(value));
		}
		AiPersonalitySelector::Sanitize(profile, static_cast<int>(type));
	}
	/** @details （詳細）新キーがない旧設定でも六項目の初期値で開始し、旧倍率は比較用として別々に保持する。 */
	float behaviorValue=1;
	if (ReadJsonFloat(json,"aiBehaviorEnabled",behaviorValue) && std::isfinite(behaviorValue)) m_spacingSettings.aiBehaviorEnabled=behaviorValue>=0.5f;
	if (ReadJsonFloat(json,"aiBehaviorType",behaviorValue) && std::isfinite(behaviorValue))
		m_spacingSettings.aiBehaviorType=static_cast<int>(std::clamp(behaviorValue,0.0f,2.0f));
	for (int type=0;type<3;++type) for (int field=0;field<6;++field)
	{
		float& coefficient=m_spacingSettings.aiBehaviors[type].*kBehaviorMembers[field];
		const std::string key="aiBehavior"+std::to_string(type)+kBehaviorKeys[field];
		if(ReadJsonFloat(json,key.c_str(),behaviorValue)) coefficient=std::isfinite(behaviorValue) ? std::clamp(behaviorValue,0.5f,2.0f) : AiUtility::BehaviorPreset(type).*kBehaviorMembers[field];
	}
	for (std::size_t style = 0; style < m_spacingSettings.aiUtilityWeights.size(); ++style)
	{
		for (std::size_t action = 0; action < std::size(kAiWeightFields); ++action)
		{
			float& weight = m_spacingSettings.aiUtilityWeights[style].*kAiWeightFields[action];
			const std::string key = std::string("aiUtility") + kAiWeightStyleNames[style] + kAiWeightActionNames[action] + "Weight";
			if (ReadJsonFloat(json, key.c_str(), weight))
				weight = std::isfinite(weight) ? std::clamp(weight, 0.1f, 3.0f) : 1.0f;
		}
		/** @details （詳細）古い保存データに項目がなければ従来の係数を使用する。 */
		for (const auto& field : kResourceDecisionFields)
		{
			float& coefficient = m_spacingSettings.aiUtilityWeights[style].resourceDecision.*field.member;
			const std::string key = std::string("aiResourceDecision") + kAiWeightStyleNames[style] + field.key;
			if (ReadJsonFloat(json, key.c_str(), coefficient))
				coefficient = std::isfinite(coefficient) ? std::clamp(coefficient, 0.0f, field.maximum) :
					AiUtility::ResourceDecision{}.*field.member;
		}
		/** @details （詳細）数値を正として復元する。名前と数値が食い違う保存データはカスタムとして扱う。 */
		int& preset = m_spacingSettings.aiResourcePresets[style];
		const std::string presetKey = std::string("aiResourceDecision") + kAiWeightStyleNames[style] + "Preset";
		if (ReadJsonFloat(json, presetKey.c_str(), value))
			preset = std::isfinite(value) && value >= 0.0f && value < std::size(kResourceDecisionPresets) &&
				std::floor(value) == value ? static_cast<int>(value) : -1;
		else
		{
			preset = -1;
			for (int candidate = 0; candidate < static_cast<int>(std::size(kResourceDecisionPresets)); ++candidate)
				if (MatchesResourcePreset(m_spacingSettings.aiUtilityWeights[style].resourceDecision, candidate))
				{ preset = candidate; break; }
		}
		if (!MatchesResourcePreset(m_spacingSettings.aiUtilityWeights[style].resourceDecision, preset)) preset = -1;
	}
	ReadJsonFloat(json, "aiRetreatDistance", m_spacingSettings.aiRetreatDistance);
	ReadJsonFloat(json, "aiDodgeDistance", m_spacingSettings.aiDodgeDistance);
	ReadJsonFloat(json, "resourceInterval", m_spacingSettings.resourceInterval);
    /** @details （詳細）キーがない旧JSONは8秒・18秒を維持する。保存するのは設定だけで成長途中の時計は保存しない。 */
    ReadJsonFloat(json,"flowerInitialSeconds",m_spacingSettings.flowerInitialSeconds);
    ReadJsonFloat(json,"flowerRegrowSeconds",m_spacingSettings.flowerRegrowSeconds);
    /** @details （詳細）光のキーがない旧保存では既定値を保ち、成長途中の時計は保存しない。 */
    auto& flowerLight=m_spacingSettings.flowerBloom;
    float flowerLightEnabled=flowerLight.enabled ? 1.f : 0.f;
    if(ReadJsonFloat(json,"flowerBloomEnabled",flowerLightEnabled) && std::isfinite(flowerLightEnabled))flowerLight.enabled=flowerLightEnabled>=.5f;
    const std::pair<const char*,float*> flowerLightValues[]={
        {"flowerBloomScale",&flowerLight.scale},{"flowerBloomStrength",&flowerLight.strength},
        {"flowerBloomBud",&flowerLight.bud},{"flowerBloomPreview",&flowerLight.preview},{"flowerBloomBurst",&flowerLight.bloom},
        {"flowerBloomReady",&flowerLight.ready},{"flowerBloomPollen",&flowerLight.pollen},{"flowerBloomHeight",&flowerLight.height},
        {"flowerBloomBurstSeconds",&flowerLight.burstSeconds},{"flowerBloomPulseSeconds",&flowerLight.pulseSeconds}};
    for(const auto& [key,value]:flowerLightValues)ReadJsonFloat(json,key,*value);
    flowerLight=flowerLight.Validated();
    m_spacingSettings.flowerInitialSeconds=HealingFlowerRules::ValidSeconds(m_spacingSettings.flowerInitialSeconds,HealingFlowerRules::kInitialGrowSeconds);
    m_spacingSettings.flowerRegrowSeconds=HealingFlowerRules::ValidSeconds(m_spacingSettings.flowerRegrowSeconds,HealingFlowerRules::kRegrowSeconds);
	ReadJsonFloat(json, "resourceModelScale", m_spacingSettings.resourceModelScale);
	ReadJsonFloat(json, "resourceModelOffsetY", m_spacingSettings.resourceModelOffsetY);
	ReadJsonFloat(json, "resourceRiseDistance", m_spacingSettings.resourceRiseDistance);
	ReadJsonFloat(json, "resourcePreviewSeconds", m_spacingSettings.resourcePreviewSeconds);
	ReadJsonFloat(json, "resourcePreviewScale", m_spacingSettings.resourcePreviewScale);
	ReadJsonFloat(json, "resourceAppearSeconds", m_spacingSettings.resourceAppearSeconds);
	ReadJsonFloat(json, "qWindup", m_spacingSettings.qWindup);
	/** @details （詳細）旧ファイルには敵用の項目がないため、保存済みの共通時間を両者へ引き継ぐ。新項目がある場合だけ敵を上書きする。 */
	m_spacingSettings.enemyQWindup = m_spacingSettings.qWindup;
	ReadJsonFloat(json, "enemyQWindup", m_spacingSettings.enemyQWindup);
	ReadJsonFloat(json, "qAnimationSpeed", m_spacingSettings.qAnimationSpeed);
	ReadJsonFloat(json, "qReleaseTiming", m_spacingSettings.qReleaseTiming);
	ReadJsonFloat(json, "qRecovery", m_spacingSettings.qRecovery);
	ReadJsonFloat(json, "qRecoilAnimationSpeed", m_spacingSettings.qRecoilAnimationSpeed);
	ReadJsonFloat(json, "qTransitionSeconds", m_spacingSettings.qTransitionSeconds);
	ReadJsonFloat(json, "attackTransitionSeconds", m_spacingSettings.attackTransitionSeconds);
	ReadJsonFloat(json, "attackEntryTransitionSeconds", m_spacingSettings.attackEntryTransitionSeconds);
	ReadJsonFloat(json, "qEntryTransitionSeconds", m_spacingSettings.qEntryTransitionSeconds);
	ReadJsonFloat(json, "locomotionTransitionSeconds", m_spacingSettings.locomotionTransitionSeconds);
	ReadJsonFloat(json, "qCooldown", m_spacingSettings.qCooldown);
	ReadJsonFloat(json, "qRange", m_spacingSettings.qRange);
	ReadJsonFloat(json, "qProjectileSpeed", m_spacingSettings.qProjectileSpeed);
	ReadJsonFloat(json, "qArrowModelScale", m_spacingSettings.qArrowModelScale);
	if (ReadJsonFloat(json, "showQArrowPreview", value)) m_spacingSettings.showQArrowPreview = value >= 0.5f;
	ReadJsonFloat(json, "qWidth", m_spacingSettings.qWidth);
	ReadJsonFloat(json, "qHitboxDisplayRadiusScale", m_spacingSettings.qHitboxDisplayRadiusScale);
	ReadJsonFloat(json, "qHitboxDisplayLengthScale", m_spacingSettings.qHitboxDisplayLengthScale);
	ReadJsonFloat(json, "qHitboxDisplayYawDegrees", m_spacingSettings.qHitboxDisplayYawDegrees);
	ReadJsonFloat(json, "qHitboxDisplayPitchDegrees", m_spacingSettings.qHitboxDisplayPitchDegrees);
	if (ReadJsonFloat(json, "qDamage", value)) m_spacingSettings.qDamage = static_cast<int>(value <= 5 ? 100 : value);
	if (ReadJsonFloat(json, "showQTelegraph", value)) m_spacingSettings.showQTelegraph = value >= 0.5f;
	/** @details （詳細）保存項目がない旧設定では、従来の照準画像と光の見た目を初期値として使う。 */
	ReadJsonFloat(json,"qAimOpacity",m_spacingSettings.qAimOpacity);
	ReadJsonFloat(json,"qAimFlowSpeed",m_spacingSettings.qAimFlowSpeed);
	ReadJsonFloat(json,"qAimFlowOpacity",m_spacingSettings.qAimFlowOpacity);
	if (ReadJsonFloat(json, "showQProjectile", value)) m_spacingSettings.showQProjectile = value >= 0.5f;
	if (ReadJsonFloat(json, "showQHitbox", value)) m_spacingSettings.showQHitbox = value >= 0.5f;
	if (ReadJsonFloat(json, "showAutoProjectileHitbox", value)) m_spacingSettings.showAutoProjectileHitbox = value >= 0.5f;
	if (ReadJsonFloat(json, "showAutoAttackTelegraph", value)) m_spacingSettings.showAutoAttackTelegraph = value >= 0.5f;
	if (ReadJsonFloat(json, "showResourceAttackTelegraph", value)) m_spacingSettings.showResourceAttackTelegraph = value >= 0.5f;
	if (ReadJsonFloat(json, "showAttackTargetMarker", value)) m_spacingSettings.showAttackTargetMarker = value >= 0.5f;
	if (ReadJsonFloat(json, "showEnemyAttackTargetMarker", value)) m_spacingSettings.showEnemyAttackTargetMarker = value >= 0.5f;
	if (ReadJsonFloat(json, "territoryPenaltyEnabled", value)) m_spacingSettings.territoryPenaltyEnabled = value >= 0.5f;
	ReadJsonFloat(json, "territoryGraceSeconds", m_spacingSettings.territoryGraceSeconds);
	ReadJsonFloat(json, "aiDodgeAttackPenalty", m_spacingSettings.aiDodgeAttackPenalty);
	ReadJsonFloat(json, "aiDodgeTerritoryPenalty", m_spacingSettings.aiDodgeTerritoryPenalty);
	ReadJsonFloat(json, "aiTerritorySafetySeconds", m_spacingSettings.aiTerritorySafetySeconds);
	ReadJsonFloat(json, "territoryDamageInterval", m_spacingSettings.territoryDamageInterval);
	if (ReadJsonFloat(json, "territoryDamage", value)) m_spacingSettings.territoryDamage = static_cast<int>(value <= 5 ? 100 : value);
	ReadJsonFloat(json, "territoryBoundaryX", m_spacingSettings.territoryBoundaryX);
	if (ReadJsonFloat(json, "arenaMap", value)) m_spacingSettings.arenaMap.map = value >= 0.5f ? 1 : 0;
	ReadJsonFloat(json, "arenaLeftFraction", m_spacingSettings.arenaMap.leftFraction);
	ReadJsonFloat(json, "arenaRightFraction", m_spacingSettings.arenaMap.rightFraction);
	m_spacingSettings.arenaMap.leftFraction = std::clamp(m_spacingSettings.arenaMap.leftFraction, 0.0f, 0.5f);
	m_spacingSettings.arenaMap.rightFraction = std::clamp(m_spacingSettings.arenaMap.rightFraction, 0.5f, 1.0f);
	m_spacingSettings.hp = std::clamp(m_spacingSettings.hp, 100, 2000);
	m_spacingSettings.playerMoveSpeed = std::clamp(m_spacingSettings.playerMoveSpeed, 50.0f, 500.0f);
	m_spacingSettings.enemyMoveSpeed = std::clamp(m_spacingSettings.enemyMoveSpeed, 50.0f, 500.0f);
	m_spacingSettings.autoProjectileSpeed = std::clamp(m_spacingSettings.autoProjectileSpeed, 100.0f, 1800.0f);
	m_spacingSettings.autoArrowModelScale = std::isfinite(m_spacingSettings.autoArrowModelScale)
		? std::clamp(m_spacingSettings.autoArrowModelScale, 0.25f, 3.0f) : 1.0f;
	m_spacingSettings.autoProjectileHitRadius = std::isfinite(m_spacingSettings.autoProjectileHitRadius)
		? std::clamp(m_spacingSettings.autoProjectileHitRadius, 0.5f, 50.0f) : 5.0f;
	m_spacingSettings.autoArrowGlowScale = std::isfinite(m_spacingSettings.autoArrowGlowScale)
		? std::clamp(m_spacingSettings.autoArrowGlowScale, 0.0f, 3.0f) : 1.0f;
	m_spacingSettings.autoArrowGlowIntensity = std::isfinite(m_spacingSettings.autoArrowGlowIntensity)
		? std::clamp(m_spacingSettings.autoArrowGlowIntensity, 0.0f, 3.0f) : 1.0f;
	m_spacingSettings.playerAutoAimHeight = std::clamp(m_spacingSettings.playerAutoAimHeight, 0.0f, 120.0f);
	m_spacingSettings.enemyAutoAimHeight = std::clamp(m_spacingSettings.enemyAutoAimHeight, 0.0f, 120.0f);
	m_spacingSettings.aiReaction = std::clamp(m_spacingSettings.aiReaction, 0.0f, 0.6f);
	m_spacingSettings.aiCommitment = std::clamp(m_spacingSettings.aiCommitment, 0.1f, 1.5f);
	m_spacingSettings.aiStyle = std::clamp(m_spacingSettings.aiStyle, 0, 3);
	m_spacingSettings.aiController = std::clamp(m_spacingSettings.aiController, 0, 2);
	m_spacingSettings.aiRetreatDistance = std::clamp(m_spacingSettings.aiRetreatDistance, 20.0f, 300.0f);
	m_spacingSettings.aiDodgeDistance = std::clamp(m_spacingSettings.aiDodgeDistance, 20.0f, 250.0f);
	m_spacingSettings.resourceInterval = std::clamp(m_spacingSettings.resourceInterval, 0.5f, 30.0f);
	m_spacingSettings.resourceModelScale = std::clamp(m_spacingSettings.resourceModelScale, 0.1f, 2.0f);
	m_spacingSettings.resourceModelOffsetY = std::clamp(m_spacingSettings.resourceModelOffsetY, -100.0f, 100.0f);
	m_spacingSettings.resourceRiseDistance = std::clamp(m_spacingSettings.resourceRiseDistance, 0.0f, 150.0f);
	m_spacingSettings.resourcePreviewSeconds = std::clamp(m_spacingSettings.resourcePreviewSeconds, 0.0f, 10.0f);
	m_spacingSettings.resourcePreviewScale = std::clamp(m_spacingSettings.resourcePreviewScale, 0.05f, 1.0f);
	m_spacingSettings.resourceAppearSeconds = std::clamp(m_spacingSettings.resourceAppearSeconds, 0.0f, 3.0f);
	m_spacingSettings.attackRange = std::clamp(m_spacingSettings.attackRange, 50.0f, 500.0f);
	/** @details （詳細）壊れた設定値や非有限値は初期値へ戻し、時間は0除算しない範囲へ収める。 */
	const auto validRangeSetting=[](float value,float fallback,float low,float high)
	{ return std::isfinite(value) ? std::clamp(value,low,high) : fallback; };
	m_spacingSettings.playerRangeOpacity=validRangeSetting(m_spacingSettings.playerRangeOpacity,0.75f,0.0f,1.0f);
	m_spacingSettings.enemyRangeOpacity=validRangeSetting(m_spacingSettings.enemyRangeOpacity,0.45f,0.0f,1.0f);
	m_spacingSettings.rangeFillOpacity=validRangeSetting(m_spacingSettings.rangeFillOpacity,0.16f,0.0f,1.0f);
	m_spacingSettings.rangeFillSeconds=validRangeSetting(m_spacingSettings.rangeFillSeconds,0.4f,0.05f,3.0f);
	m_spacingSettings.enemyRangeHighlight=validRangeSetting(m_spacingSettings.enemyRangeHighlight,1.0f,0.0f,1.0f);
	/** @details （詳細）非有限値を初期値へ戻し、不透明度と速度をUIと同じ範囲へ制限する。 */
	m_spacingSettings.qAimOpacity=validRangeSetting(m_spacingSettings.qAimOpacity,0.78f,0.0f,1.0f);
	m_spacingSettings.qAimFlowSpeed=validRangeSetting(m_spacingSettings.qAimFlowSpeed,1.0f,0.0f,4.0f);
	m_spacingSettings.qAimFlowOpacity=validRangeSetting(m_spacingSettings.qAimFlowOpacity,0.22f,0.0f,1.0f);
	m_spacingSettings.playerHitRadiusScale = std::clamp(m_spacingSettings.playerHitRadiusScale, 0.25f, 2.0f);
	m_spacingSettings.enemyHitRadiusScale = std::clamp(m_spacingSettings.enemyHitRadiusScale, 0.25f, 2.0f);
	m_spacingSettings.playerHitAxisLength = std::clamp(m_spacingSettings.playerHitAxisLength, 0.0f, 120.0f);
	m_spacingSettings.enemyHitAxisLength = std::clamp(m_spacingSettings.enemyHitAxisLength, 0.0f, 120.0f);
	m_spacingSettings.playerHitOffsetY = std::clamp(m_spacingSettings.playerHitOffsetY, -60.0f, 60.0f);
	m_spacingSettings.enemyHitOffsetY = std::clamp(m_spacingSettings.enemyHitOffsetY, -60.0f, 60.0f);
	m_spacingSettings.attackCycle = std::clamp(m_spacingSettings.attackCycle, 0.2f, 3.0f);
	m_spacingSettings.enemyAttackCycle = std::clamp(m_spacingSettings.enemyAttackCycle, 0.2f, 3.0f);
	m_spacingSettings.enemyTerritoryAttackCycle = std::clamp(m_spacingSettings.enemyTerritoryAttackCycle, 0.2f, 5.0f);
	m_spacingSettings.qWindup = std::clamp(m_spacingSettings.qWindup, 0.0f, 2.5f);
	m_spacingSettings.enemyQWindup = std::isfinite(m_spacingSettings.enemyQWindup)
		? std::clamp(m_spacingSettings.enemyQWindup, 0.0f, 2.5f) : m_spacingSettings.qWindup;
	m_spacingSettings.qAnimationSpeed = std::clamp(m_spacingSettings.qAnimationSpeed, 0.1f, 4.0f);
	m_spacingSettings.qReleaseTiming = std::clamp(m_spacingSettings.qReleaseTiming, 0.0f, 1.0f);
	m_spacingSettings.qRecovery = std::clamp(m_spacingSettings.qRecovery, 0.0f, 3.0f);
	m_spacingSettings.qRecoilAnimationSpeed = std::clamp(m_spacingSettings.qRecoilAnimationSpeed, 0.1f, 4.0f);
	m_spacingSettings.qTransitionSeconds = std::clamp(m_spacingSettings.qTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.attackTransitionSeconds = std::clamp(m_spacingSettings.attackTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.attackEntryTransitionSeconds = std::clamp(m_spacingSettings.attackEntryTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.qEntryTransitionSeconds = std::clamp(m_spacingSettings.qEntryTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.locomotionTransitionSeconds = std::clamp(m_spacingSettings.locomotionTransitionSeconds, 0.0f, 1.0f);
	m_spacingSettings.qCooldown = std::clamp(m_spacingSettings.qCooldown, 0.0f, 10.0f);
	m_spacingSettings.qRange = std::clamp(m_spacingSettings.qRange, 50.0f, 600.0f);
	m_spacingSettings.qProjectileSpeed = std::clamp(m_spacingSettings.qProjectileSpeed, 100.0f, 1800.0f);
	m_spacingSettings.qArrowModelScale = std::isfinite(m_spacingSettings.qArrowModelScale)
		? std::clamp(m_spacingSettings.qArrowModelScale, 0.25f, 3.0f) : 1.0f;
	m_spacingSettings.qWidth = std::clamp(m_spacingSettings.qWidth, 1.0f, 100.0f);
	m_spacingSettings.qHitboxDisplayRadiusScale = std::isfinite(m_spacingSettings.qHitboxDisplayRadiusScale)
		? std::clamp(m_spacingSettings.qHitboxDisplayRadiusScale, 0.1f, 3.0f) : 1.0f;
	m_spacingSettings.qHitboxDisplayLengthScale = std::isfinite(m_spacingSettings.qHitboxDisplayLengthScale)
		? std::clamp(m_spacingSettings.qHitboxDisplayLengthScale, 0.1f, 5.0f) : 1.0f;
	m_spacingSettings.qHitboxDisplayYawDegrees = std::isfinite(m_spacingSettings.qHitboxDisplayYawDegrees)
		? std::clamp(m_spacingSettings.qHitboxDisplayYawDegrees, -180.0f, 180.0f) : 0.0f;
	m_spacingSettings.qHitboxDisplayPitchDegrees = std::isfinite(m_spacingSettings.qHitboxDisplayPitchDegrees)
		? std::clamp(m_spacingSettings.qHitboxDisplayPitchDegrees, -180.0f, 180.0f) : 0.0f;
	m_spacingSettings.qDamage = std::clamp(m_spacingSettings.qDamage, 1, 500);
	m_spacingSettings.territoryGraceSeconds = std::clamp(m_spacingSettings.territoryGraceSeconds, 0.0f, 20.0f);
	m_spacingSettings.aiDodgeAttackPenalty = std::clamp(m_spacingSettings.aiDodgeAttackPenalty, 0.0f, 1000.0f);
	m_spacingSettings.aiDodgeTerritoryPenalty = std::clamp(m_spacingSettings.aiDodgeTerritoryPenalty, 0.0f, 1000.0f);
	m_spacingSettings.aiTerritorySafetySeconds = std::clamp(m_spacingSettings.aiTerritorySafetySeconds, 0.0f, 3.0f);
	m_spacingSettings.territoryDamageInterval = std::clamp(m_spacingSettings.territoryDamageInterval, 0.1f, 10.0f);
	m_spacingSettings.territoryDamage = std::clamp(m_spacingSettings.territoryDamage, 1, 500);
	return true;
}

bool BattleScene::SaveSpacingSettings() const
{
	const auto settingsPath = RuntimePaths::Settings("spacing_match_settings.json");
	std::ofstream output(RuntimePaths::TemporarySettings(settingsPath), std::ios::binary | std::ios::trunc);
	if (!output) return false;
	/** @details （詳細）位置の小数調整を保存後も保つため、小数点以下6桁で書き出す。 */
	output << std::fixed << std::setprecision(6)
		<< "{\n";
	/** @details （詳細）秒読み・開戦の表示設定も、既存の対戦設定と同じ一時ファイルへ保存する。 */
	const auto countdown=m_spacingSettings.countdown.Validated();
	const auto success=m_spacingSettings.spacingSuccess.Validated();
    const auto flowerLight=m_spacingSettings.flowerBloom.Validated();
    output<<"  \"flowerBloomEnabled\": "<<(flowerLight.enabled ? 1 : 0)<<",\n";
    const std::pair<const char*,float> flowerLightValues[]={
        {"flowerBloomScale",flowerLight.scale},{"flowerBloomStrength",flowerLight.strength},
        {"flowerBloomBud",flowerLight.bud},{"flowerBloomPreview",flowerLight.preview},{"flowerBloomBurst",flowerLight.bloom},
        {"flowerBloomReady",flowerLight.ready},{"flowerBloomPollen",flowerLight.pollen},{"flowerBloomHeight",flowerLight.height},
        {"flowerBloomBurstSeconds",flowerLight.burstSeconds},{"flowerBloomPulseSeconds",flowerLight.pulseSeconds}};
    for(const auto& [key,value]:flowerLightValues)output<<"  \""<<key<<"\": "<<value<<",\n";
	const auto bonus=m_spacingSettings.spacingBonus.Validated();
	output<<"  \"spacingBonusInvulnerabilityRingEnabled\": "<<(bonus.invulnerabilityRingEnabled ? 1 : 0)<<",\n";
	for(int side=0;side<2;++side) {
		const auto& appearance=bonus.guardAppearance[side];
		const std::string prefix=side==0 ? "spacingBonusGuardArrow" : "spacingBonusGuardQ";
		output<<"  \""<<prefix<<"MembraneScale\": "<<appearance.membrane.scale<<",\n"
			<<"  \""<<prefix<<"MembraneOpacity\": "<<appearance.membrane.opacity<<",\n"
			<<"  \""<<prefix<<"MembraneSeconds\": "<<appearance.membrane.seconds<<",\n"
			<<"  \""<<prefix<<"SparksScale\": "<<appearance.sparks.scale<<",\n"
			<<"  \""<<prefix<<"SparksOpacity\": "<<appearance.sparks.opacity<<",\n"
			<<"  \""<<prefix<<"SparksSeconds\": "<<appearance.sparks.seconds<<",\n";
	}
	output<<"  \"spacingBonusInvulnerabilityEnabled\": "<<(bonus.invulnerabilityEnabled ? 1 : 0)<<",\n"
		<<"  \"spacingBonusFastAttackEnabled\": "<<(bonus.fastAttackEnabled ? 1 : 0)<<",\n"
		<<"  \"spacingBonusGuardMembraneEnabled\": "<<(bonus.guardMembraneEnabled ? 1 : 0)<<",\n"
		<<"  \"spacingBonusGuardSparksEnabled\": "<<(bonus.guardSparksEnabled ? 1 : 0)<<",\n"
		<<"  \"spacingBonusInvulnerabilitySeconds\": "<<bonus.invulnerabilitySeconds<<",\n"
		<<"  \"spacingBonusAttackMultiplier\": "<<bonus.attackMultiplier<<",\n"
		<<"  \"spacingBonusAttackSeconds\": "<<bonus.attackSeconds<<",\n";
	output<<"  \"spacingSuccessEnabled\": "<<(success.enabled ? 1 : 0)<<",\n";
	output<<"  \"spacingSuccessRingEnabled\": "<<(success.ringEnabled ? 1 : 0)<<",\n";
	output<<"  \"spacingSuccessTextEnabled\": "<<(success.textEnabled ? 1 : 0)<<",\n";
	output<<"  \"spacingSuccessSoundEnabled\": "<<(success.soundEnabled ? 1 : 0)<<",\n";
	output<<"  \"spacingSuccessSlowEnabled\": "<<(success.slowEnabled ? 1 : 0)<<",\n";
	output<<"  \"spacingSuccessDesaturationEnabled\": "<<(success.desaturationEnabled ? 1 : 0)<<",\n";
	output<<"  \"spacingSuccessBasicInterval\": "<<success.basicInterval<<",\n";
	output<<"  \"spacingSuccessEmphasisInterval\": "<<success.emphasisInterval<<",\n";
	output<<"  \"spacingSuccessRingScale\": "<<success.ringScale<<",\n";
	output<<"  \"spacingSuccessRingStrength\": "<<success.ringStrength<<",\n";
	output<<"  \"spacingSuccessRingSeconds\": "<<success.ringSeconds<<",\n";
	output<<"  \"spacingSuccessTextX\": "<<success.textX<<",\n";
	output<<"  \"spacingSuccessTextY\": "<<success.textY<<",\n";
	output<<"  \"spacingSuccessTextSize\": "<<success.textSize<<",\n";
	output<<"  \"spacingSuccessTextSeconds\": "<<success.textSeconds<<",\n";
	output<<"  \"spacingSuccessVolume\": "<<success.volume<<",\n";
	output<<"  \"spacingSuccessSlowScale\": "<<success.slowScale<<",\n";
	output<<"  \"spacingSuccessHoldSeconds\": "<<success.holdSeconds<<",\n";
	output<<"  \"spacingSuccessRecoverySeconds\": "<<success.recoverySeconds<<",\n";
	output<<"  \"spacingSuccessDesaturation\": "<<success.desaturation<<",\n";
	output<<"  \"battleSeVolume\": "<<(std::isfinite(m_spacingSettings.seVolume) ? std::clamp(m_spacingSettings.seVolume,0.f,1.f) : 1.f)<<",\n";
	output<<"  \"battleCountdownX\": "<<countdown.countdownX<<",\n"
		<<"  \"battleCountdownY\": "<<countdown.countdownY<<",\n"
		<<"  \"battleCountdownScale\": "<<countdown.countdownScale<<",\n"
		<<"  \"battleStartX\": "<<countdown.startX<<",\n"
		<<"  \"battleStartY\": "<<countdown.startY<<",\n"
		<<"  \"battleStartScale\": "<<countdown.startScale<<",\n"
		<<"  \"battleCountdownDigitPopStrength\": "<<countdown.digitPopStrength<<",\n"
		<<"  \"battleCountdownLightStrength\": "<<countdown.countdownLightStrength<<",\n"
		<<"  \"battleStartLightStrength\": "<<countdown.startLightStrength<<",\n"
		<<"  \"battleCountdownVolume\": "<<countdown.countdownVolume<<",\n"
		<<"  \"battleStartVolume\": "<<countdown.startVolume<<",\n";
	/** @details （詳細）勝利と敗北を独立したキーで保存し、AIや他のUIの調整値も従来どおり一緒に保存する。 */
	for (int side=0;side<2;++side)
	{
		const auto settings=m_spacingSettings.battleEnding[side].Validated(side==0);
		const std::string prefix=side==0 ? "battleEndingVictory" : "battleEndingDefeat";
		output<<"  \""<<prefix<<"BlurStrength\": "<<settings.blurStrength<<",\n"
			<<"  \""<<prefix<<"PopScale\": "<<settings.popScale<<",\n"
			<<"  \""<<prefix<<"EnterSeconds\": "<<settings.enterSeconds<<",\n"
			<<"  \""<<prefix<<"HoldSeconds\": "<<settings.holdSeconds<<",\n"
			<<"  \""<<prefix<<"ExitSeconds\": "<<settings.exitSeconds<<",\n"
			<<"  \""<<prefix<<"Volume\": "<<settings.volume<<",\n";
	}
	/** @details （詳細）簡単操作・通常操作の配置を独立したキーでまとめて保存する。 */
	for (int mode=0;mode<2;++mode)
	{
		const auto& layout=m_spacingSettings.controlGuides[mode];
		const std::string prefix="controlGuide"+std::to_string(mode);
		const auto write=[&](const std::string& suffix,float value)
		{
			output<<"  \""<<prefix<<suffix<<"\": "<<value<<",\n";
		};
		write("Visible",layout.visible ? 1.f : 0.f);
		write("X",layout.offset.x); write("Y",layout.offset.y); write("Scale",layout.scale);
		write("BackgroundVisible",layout.backgroundVisible ? 1.f : 0.f);
		write("BackgroundX",layout.backgroundOffset.x); write("BackgroundY",layout.backgroundOffset.y);
		write("BackgroundWidth",layout.backgroundSize.x); write("BackgroundHeight",layout.backgroundSize.y);
		for (int i=0;i<4;++i)
		{
			const auto& part=layout.parts[i];
			const std::string key="Part"+std::to_string(i);
			write(key+"Visible",part.visible ? 1.f : 0.f);
			write(key+"X",part.offset.x); write(key+"Y",part.offset.y); write(key+"Scale",part.scale);
			write(key+"IconX",part.iconOffset.x); write(key+"IconY",part.iconOffset.y); write(key+"IconScale",part.iconScale);
			write(key+"TextX",part.textOffset.x); write(key+"TextY",part.textOffset.y); write(key+"TextScale",part.textScale);
			write(key+"PlusScale",part.plusScale);
			write(key+"AKeyX",part.aKeyOffset.x); write(key+"AKeyY",part.aKeyOffset.y);
			write(key+"PlusX",part.plusOffset.x); write(key+"PlusY",part.plusOffset.y);
			write(key+"LeftMouseX",part.leftMouseOffset.x); write(key+"LeftMouseY",part.leftMouseOffset.y);
		}
	}
	for (int side=0;side<2;++side)
	{
		const auto& layout=m_spacingSettings.overheadLayout[side];
		const std::string key="overheadLayout"+std::to_string(side);
		output<<"  \""<<key<<"X\": "<<layout.offset.x<<",\n"
			<<"  \""<<key<<"Y\": "<<layout.offset.y<<",\n"
			<<"  \""<<key<<"Origin\": "<<(layout.showOrigin ? 1 : 0)<<",\n"
			<<"  \""<<key<<"Bounds\": "<<(layout.showBounds ? 1 : 0)<<",\n";
	}
	for (int side=0;side<2;++side) for (int part=0;part<4;++part)
	{
		const auto& item=m_spacingSettings.overhead[side][part];
		const std::string key="overhead"+std::to_string(side)+"Part"+std::to_string(part);
		output<<"  \""<<key<<"Visible\": "<<(item.visible ? 1 : 0)<<",\n"
			<<"  \""<<key<<"X\": "<<item.offset.x<<",\n"
			<<"  \""<<key<<"Y\": "<<item.offset.y<<",\n"
			<<"  \""<<key<<"Scale\": "<<item.scale<<",\n";
		if (part==3)
			output<<"  \""<<key<<"WidthScale\": "<<item.frameSize.x<<",\n"
				<<"  \""<<key<<"HeightScale\": "<<item.frameSize.y<<",\n";
	}
	for (std::size_t i = 0; i < m_spacingSettings.overlay.size(); ++i)
	{
		const auto& line = m_spacingSettings.overlay[i];
		const std::string base = std::string("overlay_") + kOverlaySettingNames[i];
		output << "  \"" << base << "_text\": \"" << EscapeJsonString(line.text) << "\",\n";
		for (int channel = 0; channel < 4; ++channel)
			output << "  \"" << base << "_" << "rgba"[channel] << "\": " << line.color[channel] << ",\n";
	}
	output
		<< "  \"minimumCameraZoom\": " << m_spacingSettings.minimumCameraZoom << ",\n"
		<< "  \"playerGaugeOffsetX\": " << m_spacingSettings.playerGaugeOffset.x << ",\n"
		<< "  \"playerGaugeOffsetY\": " << m_spacingSettings.playerGaugeOffset.y << ",\n"
		<< "  \"enemyGaugeOffsetX\": " << m_spacingSettings.enemyGaugeOffset.x << ",\n"
		<< "  \"enemyGaugeOffsetY\": " << m_spacingSettings.enemyGaugeOffset.y << ",\n"
		<< "  \"playerGaugeWidth\": " << m_spacingSettings.playerGaugeScale.x << ",\n"
		<< "  \"playerGaugeHeight\": " << m_spacingSettings.playerGaugeScale.y << ",\n"
		<< "  \"enemyGaugeWidth\": " << m_spacingSettings.enemyGaugeScale.x << ",\n"
		<< "  \"enemyGaugeHeight\": " << m_spacingSettings.enemyGaugeScale.y << ",\n"
		<< "  \"arenaShowForest\": " << (m_spacingSettings.arenaBackdrop.showForest ? 1 : 0) << ",\n"
		<< "  \"arenaShowShadow\": " << (m_spacingSettings.arenaBackdrop.showShadow ? 1 : 0) << ",\n"
		<< "  \"arenaShowMist\": " << (m_spacingSettings.arenaBackdrop.showMist ? 1 : 0) << ",\n"
		<< "  \"arenaForestBrightness\": " << m_spacingSettings.arenaBackdrop.brightness << ",\n"
		<< "  \"arenaForestScale\": " << m_spacingSettings.arenaBackdrop.forestScale << ",\n"
		<< "  \"arenaShadowOpacity\": " << m_spacingSettings.arenaBackdrop.shadowOpacity << ",\n"
		<< "  \"arenaMistDensity\": " << m_spacingSettings.arenaBackdrop.mistDensity << ",\n"
		<< "  \"arenaSlopeHeight\": " << m_spacingSettings.arenaSlopeHeight << ",\n"
		<< "  \"arenaSlopeWidth\": " << m_spacingSettings.arenaSlopeWidth << ",\n"
		<< "  \"showTerritoryRing\": " << (m_spacingSettings.showTerritoryRing ? 1 : 0) << ",\n"
		<< "  \"showTerritoryEdgeWarning\": " << (m_spacingSettings.showTerritoryEdgeWarning ? 1 : 0) << ",\n"
		<< "  \"territoryWarningR\": " << m_spacingSettings.territoryWarningColor[0] << ",\n"
		<< "  \"territoryWarningG\": " << m_spacingSettings.territoryWarningColor[1] << ",\n"
		<< "  \"territoryWarningB\": " << m_spacingSettings.territoryWarningColor[2] << ",\n"
		<< "  \"territoryEdgeR\": " << m_spacingSettings.territoryEdgeColor[0] << ",\n"
		<< "  \"territoryEdgeG\": " << m_spacingSettings.territoryEdgeColor[1] << ",\n"
		<< "  \"territoryEdgeB\": " << m_spacingSettings.territoryEdgeColor[2] << ",\n"
		<< "  \"territoryRingOpacity\": " << m_spacingSettings.territoryRingOpacity << ",\n"
		<< "  \"territoryEdgeOpacity\": " << m_spacingSettings.territoryEdgeOpacity << ",\n"
		<< "  \"showDepthShadow\": " << (m_spacingSettings.showDepthShadow ? 1 : 0) << ",\n"
		<< "  \"depthShadowOpacity\": " << m_spacingSettings.depthShadowOpacity << ",\n"
		<< "  \"depthShadowScale\": " << m_spacingSettings.depthShadowScale << ",\n"
		<< "  \"showFootShadow\": " << (m_spacingSettings.showFootShadow ? 1 : 0) << ",\n"
		<< "  \"footShadowOpacity\": " << m_spacingSettings.footShadowOpacity << ",\n"
		<< "  \"footShadowRadius\": " << m_spacingSettings.footShadowRadius << ",\n"
		<< "  \"shadowLightAzimuth\": " << m_spacingSettings.shadowLightAzimuth << ",\n"
		<< "  \"shadowLightElevation\": " << m_spacingSettings.shadowLightElevation << ",\n"
		<< "  \"hudScale\": " << m_spacingSettings.hudScale << ",\n"
		<< "  \"hudPlayerOffsetX\": " << m_spacingSettings.hudPlayerOffsetX << ",\n"
		<< "  \"hudPlayerOffsetY\": " << m_spacingSettings.hudPlayerOffsetY << ",\n"
		<< "  \"hudEnemyOffsetX\": " << m_spacingSettings.hudEnemyOffsetX << ",\n"
		<< "  \"hudEnemyOffsetY\": " << m_spacingSettings.hudEnemyOffsetY << ",\n"
		<< "  \"qHudOffsetX\": " << m_spacingSettings.qHudOffsetX << ",\n"
		<< "  \"qHudOffsetY\": " << m_spacingSettings.qHudOffsetY << ",\n"
		<< "  \"qHudScale\": " << m_spacingSettings.qHudScale << ",\n"
		<< "  \"hp\": " << m_spacingSettings.hp << ",\n"
		<< "  \"playerMoveSpeed\": " << m_spacingSettings.playerMoveSpeed << ",\n"
		<< "  \"enemyMoveSpeed\": " << m_spacingSettings.enemyMoveSpeed << ",\n"
		<< "  \"autoProjectileSpeed\": " << m_spacingSettings.autoProjectileSpeed << ",\n"
		<< "  \"autoArrowModelScale\": " << m_spacingSettings.autoArrowModelScale << ",\n"
		<< "  \"autoProjectileHitRadius\": " << m_spacingSettings.autoProjectileHitRadius << ",\n"
		<< "  \"autoArrowGlowScale\": " << m_spacingSettings.autoArrowGlowScale << ",\n"
		<< "  \"autoArrowGlowIntensity\": " << m_spacingSettings.autoArrowGlowIntensity << ",\n"
		<< "  \"showAutoArrowPreview\": " << (m_spacingSettings.showAutoArrowPreview ? 1 : 0) << ",\n"
		<< "  \"playerAutoSpawnX\": " << m_spacingSettings.playerAutoSpawnOffset.x << ",\n"
		<< "  \"playerAutoSpawnY\": " << m_spacingSettings.playerAutoSpawnOffset.y << ",\n"
		<< "  \"playerAutoSpawnZ\": " << m_spacingSettings.playerAutoSpawnOffset.z << ",\n"
		<< "  \"enemyAutoSpawnX\": " << m_spacingSettings.enemyAutoSpawnOffset.x << ",\n"
		<< "  \"enemyAutoSpawnY\": " << m_spacingSettings.enemyAutoSpawnOffset.y << ",\n"
		<< "  \"enemyAutoSpawnZ\": " << m_spacingSettings.enemyAutoSpawnOffset.z << ",\n"
		<< "  \"playerQSpawnX\": " << m_spacingSettings.playerQSpawnOffset.x << ",\n"
		<< "  \"playerQSpawnY\": " << m_spacingSettings.playerQSpawnOffset.y << ",\n"
		<< "  \"playerQSpawnZ\": " << m_spacingSettings.playerQSpawnOffset.z << ",\n"
		<< "  \"enemyQSpawnX\": " << m_spacingSettings.enemyQSpawnOffset.x << ",\n"
		<< "  \"enemyQSpawnY\": " << m_spacingSettings.enemyQSpawnOffset.y << ",\n"
		<< "  \"enemyQSpawnZ\": " << m_spacingSettings.enemyQSpawnOffset.z << ",\n"
		<< "  \"playerAutoAimHeight\": " << m_spacingSettings.playerAutoAimHeight << ",\n"
		<< "  \"enemyAutoAimHeight\": " << m_spacingSettings.enemyAutoAimHeight << ",\n"
		<< "  \"attackRange\": " << m_spacingSettings.attackRange << ",\n"
		<< "  \"playerRangeOpacity\": " << m_spacingSettings.playerRangeOpacity << ",\n"
		<< "  \"enemyRangeOpacity\": " << m_spacingSettings.enemyRangeOpacity << ",\n"
		<< "  \"rangeFillOpacity\": " << m_spacingSettings.rangeFillOpacity << ",\n"
		<< "  \"rangeFillSeconds\": " << m_spacingSettings.rangeFillSeconds << ",\n"
		<< "  \"enemyRangeHighlight\": " << m_spacingSettings.enemyRangeHighlight << ",\n"
		<< "  \"playerRangeRotationEnabled\": " << (m_spacingSettings.rangeRotation[0].enabled ? 1 : 0) << ",\n"
		<< "  \"playerRangeRotationClockwise\": " << (m_spacingSettings.rangeRotation[0].clockwise ? 1 : 0) << ",\n"
		<< "  \"playerRangeRotationSeconds\": " << m_spacingSettings.rangeRotation[0].seconds << ",\n"
		<< "  \"enemyRangeRotationEnabled\": " << (m_spacingSettings.rangeRotation[1].enabled ? 1 : 0) << ",\n"
		<< "  \"enemyRangeRotationClockwise\": " << (m_spacingSettings.rangeRotation[1].clockwise ? 1 : 0) << ",\n"
		<< "  \"enemyRangeRotationSeconds\": " << m_spacingSettings.rangeRotation[1].seconds << ",\n"
		<< "  \"playerHitRadiusScale\": " << m_spacingSettings.playerHitRadiusScale << ",\n"
		<< "  \"enemyHitRadiusScale\": " << m_spacingSettings.enemyHitRadiusScale << ",\n"
		<< "  \"playerHitAxisLength\": " << m_spacingSettings.playerHitAxisLength << ",\n"
		<< "  \"enemyHitAxisLength\": " << m_spacingSettings.enemyHitAxisLength << ",\n"
		<< "  \"playerHitOffsetY\": " << m_spacingSettings.playerHitOffsetY << ",\n"
		<< "  \"enemyHitOffsetY\": " << m_spacingSettings.enemyHitOffsetY << ",\n"
		<< "  \"showPlayerHitCapsule\": " << (m_drawPlayerBS ? 1 : 0) << ",\n"
		<< "  \"showEnemyHitCapsule\": " << (m_drawEnemyBS ? 1 : 0) << ",\n"
		<< "  \"attackCycle\": " << m_spacingSettings.attackCycle << ",\n"
		<< "  \"enemyAttackCycle\": " << m_spacingSettings.enemyAttackCycle << ",\n"
		<< "  \"enemyTerritoryAttackCycle\": " << m_spacingSettings.enemyTerritoryAttackCycle << ",\n"
		<< "  \"playerAttackPrepareRatio\": " << m_spacingSettings.playerAttackPhases.prepare << ",\n"
		<< "  \"playerAttackCommitRatio\": " << m_spacingSettings.playerAttackPhases.commit << ",\n"
		<< "  \"playerAttackRecoveryRatio\": " << m_spacingSettings.playerAttackPhases.recovery << ",\n"
		<< "  \"enemyAttackPrepareRatio\": " << m_spacingSettings.enemyAttackPhases.prepare << ",\n"
		<< "  \"enemyAttackCommitRatio\": " << m_spacingSettings.enemyAttackPhases.commit << ",\n"
		<< "  \"enemyAttackRecoveryRatio\": " << m_spacingSettings.enemyAttackPhases.recovery << ",\n"
		<< "  \"aiReaction\": " << m_spacingSettings.aiReaction << ",\n"
		<< "  \"aiCommitment\": " << m_spacingSettings.aiCommitment << ",\n"
		<< "  \"aiStyle\": " << m_spacingSettings.aiStyle << ",\n"
		<< "  \"aiController\": " << m_spacingSettings.aiController << ",\n"
		<< "  \"aiPersonality\": " << std::clamp(m_spacingSettings.aiPersonality, 0, 2) << ",\n"
		<< "  \"aiPersonalityTolerance\": " << AiPersonalitySelector::ClampTolerance(m_spacingSettings.aiPersonalityTolerance) << ",\n";
	for (std::size_t type = 0; type < m_spacingSettings.aiPersonalityProfiles.size(); ++type)
	{
		auto profile = m_spacingSettings.aiPersonalityProfiles[type];
		AiPersonalitySelector::Sanitize(profile, static_cast<int>(type));
		for (std::size_t rank = 0; rank < profile.priorities.size(); ++rank)
			output << "  \"aiPersonality" << type << "Priority" << rank << "\": " << static_cast<int>(profile.priorities[rank]) << ",\n";
	}
	output<<"  \"aiBehaviorEnabled\": "<<(m_spacingSettings.aiBehaviorEnabled ? 1 : 0)<<",\n"
		<<"  \"aiBehaviorType\": "<<m_spacingSettings.aiBehaviorType<<",\n";
	for(int type=0;type<3;++type) for(int field=0;field<6;++field)
		output<<"  \"aiBehavior"<<type<<kBehaviorKeys[field]<<"\": "<<(m_spacingSettings.aiBehaviors[type].*kBehaviorMembers[field])<<",\n";
	for (std::size_t style = 0; style < m_spacingSettings.aiUtilityWeights.size(); ++style)
	{
		for (std::size_t action = 0; action < std::size(kAiWeightFields); ++action)
		{
			output << "  \"aiUtility" << kAiWeightStyleNames[style] << kAiWeightActionNames[action]
				<< "Weight\": " << m_spacingSettings.aiUtilityWeights[style].*kAiWeightFields[action] << ",\n";
		}
		for (const auto& field : kResourceDecisionFields)
			output << "  \"aiResourceDecision" << kAiWeightStyleNames[style] << field.key << "\": "
				<< m_spacingSettings.aiUtilityWeights[style].resourceDecision.*field.member << ",\n";
		const int preset = m_spacingSettings.aiResourcePresets[style];
		output << "  \"aiResourceDecision" << kAiWeightStyleNames[style] << "Preset\": "
			<< (MatchesResourcePreset(m_spacingSettings.aiUtilityWeights[style].resourceDecision, preset) ? preset : -1) << ",\n";
	}
	output
		<< "  \"aiRetreatDistance\": " << m_spacingSettings.aiRetreatDistance << ",\n"
		<< "  \"aiDodgeDistance\": " << m_spacingSettings.aiDodgeDistance << ",\n"
		<< "  \"resourceInterval\": " << m_spacingSettings.resourceInterval << ",\n"
        << "  \"flowerInitialSeconds\": " << HealingFlowerRules::ValidSeconds(m_spacingSettings.flowerInitialSeconds,HealingFlowerRules::kInitialGrowSeconds) << ",\n"
        << "  \"flowerRegrowSeconds\": " << HealingFlowerRules::ValidSeconds(m_spacingSettings.flowerRegrowSeconds,HealingFlowerRules::kRegrowSeconds) << ",\n"
		<< "  \"resourceModelScale\": " << m_spacingSettings.resourceModelScale << ",\n"
		<< "  \"resourceModelOffsetY\": " << m_spacingSettings.resourceModelOffsetY << ",\n"
		<< "  \"resourceRiseDistance\": " << m_spacingSettings.resourceRiseDistance << ",\n"
		<< "  \"resourcePreviewSeconds\": " << m_spacingSettings.resourcePreviewSeconds << ",\n"
		<< "  \"resourcePreviewScale\": " << m_spacingSettings.resourcePreviewScale << ",\n"
		<< "  \"resourceAppearSeconds\": " << m_spacingSettings.resourceAppearSeconds << ",\n"
		<< "  \"qWindup\": " << m_spacingSettings.qWindup << ",\n"
		<< "  \"enemyQWindup\": " << m_spacingSettings.enemyQWindup << ",\n"
		<< "  \"qAnimationSpeed\": " << m_spacingSettings.qAnimationSpeed << ",\n"
		<< "  \"qReleaseTiming\": " << m_spacingSettings.qReleaseTiming << ",\n"
		<< "  \"qRecovery\": " << m_spacingSettings.qRecovery << ",\n"
		<< "  \"qRecoilAnimationSpeed\": " << m_spacingSettings.qRecoilAnimationSpeed << ",\n"
		<< "  \"qTransitionSeconds\": " << m_spacingSettings.qTransitionSeconds << ",\n"
		<< "  \"attackTransitionSeconds\": " << m_spacingSettings.attackTransitionSeconds << ",\n"
		<< "  \"attackEntryTransitionSeconds\": " << m_spacingSettings.attackEntryTransitionSeconds << ",\n"
		<< "  \"qEntryTransitionSeconds\": " << m_spacingSettings.qEntryTransitionSeconds << ",\n"
		<< "  \"locomotionTransitionSeconds\": " << m_spacingSettings.locomotionTransitionSeconds << ",\n"
		<< "  \"qCooldown\": " << m_spacingSettings.qCooldown << ",\n"
		<< "  \"qRange\": " << m_spacingSettings.qRange << ",\n"
		<< "  \"qProjectileSpeed\": " << m_spacingSettings.qProjectileSpeed << ",\n"
		<< "  \"qArrowModelScale\": " << m_spacingSettings.qArrowModelScale << ",\n"
		<< "  \"showQArrowPreview\": " << (m_spacingSettings.showQArrowPreview ? 1 : 0) << ",\n"
		<< "  \"qWidth\": " << m_spacingSettings.qWidth << ",\n"
		<< "  \"qHitboxDisplayRadiusScale\": " << m_spacingSettings.qHitboxDisplayRadiusScale << ",\n"
		<< "  \"qHitboxDisplayLengthScale\": " << m_spacingSettings.qHitboxDisplayLengthScale << ",\n"
		<< "  \"qHitboxDisplayYawDegrees\": " << m_spacingSettings.qHitboxDisplayYawDegrees << ",\n"
		<< "  \"qHitboxDisplayPitchDegrees\": " << m_spacingSettings.qHitboxDisplayPitchDegrees << ",\n"
		<< "  \"qDamage\": " << m_spacingSettings.qDamage << ",\n"
		<< "  \"showQTelegraph\": " << (m_spacingSettings.showQTelegraph ? 1 : 0) << ",\n"
		<< "  \"qAimOpacity\": " << m_spacingSettings.qAimOpacity << ",\n"
		<< "  \"qAimFlowSpeed\": " << m_spacingSettings.qAimFlowSpeed << ",\n"
		<< "  \"qAimFlowOpacity\": " << m_spacingSettings.qAimFlowOpacity << ",\n"
		<< "  \"showQProjectile\": " << (m_spacingSettings.showQProjectile ? 1 : 0) << ",\n"
		<< "  \"showQHitbox\": " << (m_spacingSettings.showQHitbox ? 1 : 0) << ",\n"
		<< "  \"showAutoProjectileHitbox\": " << (m_spacingSettings.showAutoProjectileHitbox ? 1 : 0) << ",\n"
		<< "  \"showAutoAttackTelegraph\": " << (m_spacingSettings.showAutoAttackTelegraph ? 1 : 0) << ",\n"
		<< "  \"showResourceAttackTelegraph\": " << (m_spacingSettings.showResourceAttackTelegraph ? 1 : 0) << ",\n"
		<< "  \"showAttackTargetMarker\": " << (m_spacingSettings.showAttackTargetMarker ? 1 : 0) << ",\n"
		<< "  \"showEnemyAttackTargetMarker\": " << (m_spacingSettings.showEnemyAttackTargetMarker ? 1 : 0) << ",\n"
		<< "  \"territoryPenaltyEnabled\": " << (m_spacingSettings.territoryPenaltyEnabled ? 1 : 0) << ",\n"
		<< "  \"territoryGraceSeconds\": " << m_spacingSettings.territoryGraceSeconds << ",\n"
		<< "  \"aiDodgeAttackPenalty\": " << m_spacingSettings.aiDodgeAttackPenalty << ",\n"
		<< "  \"aiDodgeTerritoryPenalty\": " << m_spacingSettings.aiDodgeTerritoryPenalty << ",\n"
		<< "  \"aiTerritorySafetySeconds\": " << m_spacingSettings.aiTerritorySafetySeconds << ",\n"
		<< "  \"territoryDamageInterval\": " << m_spacingSettings.territoryDamageInterval << ",\n"
		<< "  \"territoryDamage\": " << m_spacingSettings.territoryDamage << ",\n"
		<< "  \"arenaMap\": " << m_spacingSettings.arenaMap.map << ",\n"
		<< "  \"arenaLeftFraction\": " << m_spacingSettings.arenaMap.leftFraction << ",\n"
		<< "  \"arenaRightFraction\": " << m_spacingSettings.arenaMap.rightFraction << ",\n"
		<< "  \"territoryBoundaryX\": " << m_spacingSettings.territoryBoundaryX << "\n"
		<< ",\n  \"characterLightingEnabled\": " << (m_spacingSettings.characterLighting.enabled ? 1 : 0)
        << ",\n  \"characterLightingKeyIntensity\": " << m_spacingSettings.characterLighting.keyIntensity
        << ",\n  \"characterLightingFillIntensity\": " << m_spacingSettings.characterLighting.fillIntensity
        << ",\n  \"characterLightingBackIntensity\": " << m_spacingSettings.characterLighting.backIntensity
        << ",\n  \"characterLightingAmbientIntensity\": " << m_spacingSettings.characterLighting.ambientIntensity
        << ",\n  \"characterLightingFillAzimuth\": " << m_spacingSettings.characterLighting.fillAzimuth
        << ",\n  \"characterLightingFillElevation\": " << m_spacingSettings.characterLighting.fillElevation
        << ",\n  \"characterLightingBackAzimuth\": " << m_spacingSettings.characterLighting.backAzimuth
        << ",\n  \"characterLightingBackElevation\": " << m_spacingSettings.characterLighting.backElevation
        << ",\n  \"characterLightingKeyColor0\": " << m_spacingSettings.characterLighting.keyColor[0]
        << ",\n  \"characterLightingKeyColor1\": " << m_spacingSettings.characterLighting.keyColor[1]
        << ",\n  \"characterLightingKeyColor2\": " << m_spacingSettings.characterLighting.keyColor[2]
        << ",\n  \"characterLightingFillColor0\": " << m_spacingSettings.characterLighting.fillColor[0]
        << ",\n  \"characterLightingFillColor1\": " << m_spacingSettings.characterLighting.fillColor[1]
        << ",\n  \"characterLightingFillColor2\": " << m_spacingSettings.characterLighting.fillColor[2]
        << ",\n  \"characterLightingBackColor0\": " << m_spacingSettings.characterLighting.backColor[0]
        << ",\n  \"characterLightingBackColor1\": " << m_spacingSettings.characterLighting.backColor[1]
        << ",\n  \"characterLightingBackColor2\": " << m_spacingSettings.characterLighting.backColor[2]
        << ",\n  \"characterLightingAmbientColor0\": " << m_spacingSettings.characterLighting.ambientColor[0]
        << ",\n  \"characterLightingAmbientColor1\": " << m_spacingSettings.characterLighting.ambientColor[1]
        << ",\n  \"characterLightingAmbientColor2\": " << m_spacingSettings.characterLighting.ambientColor[2]
        << "}\n";
	return RuntimePaths::CommitSettings(output, settingsPath);
}

bool BattleScene::LoadPlayerModelSettings()
{
	const auto settingsPath = RuntimePaths::Settings("player_model_settings.json");
	std::ifstream input(settingsPath, std::ios::binary);
	if (!input)
	{
		return false;
	}

	const std::string json(
		(std::istreambuf_iterator<char>(input)),
		std::istreambuf_iterator<char>());
	float scaleMultiplier = 1.0f;
	Vector3 spawnOffset = Vector3::Zero;
	if (!ReadJsonFloat(json, "characterScaleMultiplier", scaleMultiplier) ||
		!ReadJsonFloat(json, "x", spawnOffset.x) ||
		!ReadJsonFloat(json, "y", spawnOffset.y) ||
		!ReadJsonFloat(json, "z", spawnOffset.z))
	{
		return false;
	}

	m_archerScaleMultiplier = std::clamp(scaleMultiplier, 0.5f, 3.0f);
	spawnOffset.x = std::clamp(spawnOffset.x, -200.0f, 200.0f);
	spawnOffset.y = std::clamp(spawnOffset.y, -200.0f, 200.0f);
	spawnOffset.z = std::clamp(spawnOffset.z, -200.0f, 200.0f);
	// 旧「見た目設定」の通常攻撃位置を、新しい対戦設定の初期値として引き継ぐ。
	m_spacingSettings.playerAutoSpawnOffset = spawnOffset;
	return true;
}

bool BattleScene::SavePlayerModelSettings() const
{
	const auto settingsPath = RuntimePaths::Settings("player_model_settings.json");
	std::ofstream output(RuntimePaths::TemporarySettings(settingsPath), std::ios::binary | std::ios::trunc);
	if (!output)
	{
		return false;
	}

	output << std::fixed << std::setprecision(4)
		<< "{\n"
		<< "  \"characterScaleMultiplier\": " << m_archerScaleMultiplier << ",\n"
		<< "  \"projectileSpawnOffset\": {\n"
		<< "    \"x\": " << m_spacingSettings.playerAutoSpawnOffset.x << ",\n"
		<< "    \"y\": " << m_spacingSettings.playerAutoSpawnOffset.y << ",\n"
		<< "    \"z\": " << m_spacingSettings.playerAutoSpawnOffset.z << "\n"
		<< "  }\n"
		<< "}\n";
	return RuntimePaths::CommitSettings(output, settingsPath);
}
