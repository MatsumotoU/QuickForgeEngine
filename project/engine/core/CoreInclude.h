#pragma once

/// @file
/// @brief EngineCore とその利用先で共通に使う数学型と汎用コンテナ

// SafeVector が使うエラー報告とログのマクロを先に定義する
#include "EngineDefines.h"
#include "math/MathInclude.h"

#include "memory/FramePool.h"
#include "memory/MoveToTopStack.h"
#include "memory/MultidimensionalArray.h"
#include "memory/SafeVector.h"
#include "memory/SparseSets.h"
#include "memory/UniqueContainer.h"
#include "memory/VariableLengthPool.h"
