/** @file
 * @brief （概要）アプリケーションの起動入口と、初期画面サイズなど起動に使う共通定義。
 */
#pragma once

#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <windows.h>
#include <assert.h>
#include <functional>
#include <locale.h>
#include <string>
#include <cstdint>

#pragma warning(push)
#pragma warning(disable:4005)

#pragma warning(pop)

constexpr uint32_t SCREEN_WIDTH = 1280; ///< @brief （概要）起動時の画面横幅（px）。UIの基準解像度にも使う既存値。
constexpr uint32_t SCREEN_HEIGHT = 720; ///< @brief （概要）起動時の画面縦幅（px）。横幅と組み合わせる。
