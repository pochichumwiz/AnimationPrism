#pragma once
#include <QWidget>

#include "CornerDecor.h"
#include "SmoothUi.h"
#include "WindowTweaks.h"

// Функция оставлена под старым именем, чтобы Application.cpp менять не пришлось:
// ставит украшения окна, плавность интерфейса, переименование и чёрно-белые иконки.
inline void showGreeting(QWidget* parent)
{
    installCornerDecor(parent);
    installWindowTweaks();
    installSmoothUi();
}
