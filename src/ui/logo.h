// The icon of the program: the Q of our own letters, as it also stands in the hall.
#pragma once
#include "render/material.h"
#include <string>

Image drawIcon(int size);
bool saveIcon(const std::string& path);   // an .ico with every size Windows asks for
