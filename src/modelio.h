#pragma once

#include "geometry.h"

#include <QString>

inline constexpr int maxModelObjects = 1000;

bool saveModel(const QString &path, const Model &model, QString &error);
bool loadModel(const QString &path, Model &model, QString &error);
