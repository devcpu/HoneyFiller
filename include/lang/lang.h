/**
 * @file lang.h
 * @brief Compile-time language selection.
 *
 * The language is set via build flag in platformio.ini:
 * -DLANG_DE for German, -DLANG_EN for English.
 */

#pragma once

#if defined(LANG_EN)
    #include "lang_en.h"
#elif defined(LANG_DE)
    #include "lang_de.h"
#else
    // Default: German
    #include "lang_de.h"
#endif
