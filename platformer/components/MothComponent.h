#pragma once

#include "MathUtil.h"

// A moth in a swarm (see MothSystem). With no light in range it flutters back toward home
struct MothComponent {
    ECSEngine::Point2D home;
};