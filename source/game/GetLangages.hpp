// game/GetLangages.hpp -- OWNER: WP4a (shared by WP4b screens).  Port of the one field of GetLangages.cs (Assembly-CSharp-firstpass) the UI uses:
// `GetLangages.m_langagesNumber` = DevInit's language argument (0 JA, 1 EN, 2 KO, 3 TC, 4 SC).  Fixed to DQV_LANG (English) for now.
#pragma once
#include "config.h"

struct GetLangages {
  static inline int m_langagesNumber = DQV_LANG;
};
