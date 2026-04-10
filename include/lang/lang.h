/**
 * @file lang.h
 * @brief Sprach-Auswahl zur Kompilierzeit.
 *
 * Die Sprache wird via Build-Flag in platformio.ini gesetzt:
 * -DLANG_DE fuer Deutsch, -DLANG_EN fuer Englisch.
 */

#pragma once

#if defined(LANG_EN)
    #include "lang_en.h"
#elif defined(LANG_DE)
    #include "lang_de.h"
#else
    // Default: Deutsch
    #include "lang_de.h"
#endif
