#ifndef SEETHE_H
#define SEETHE_H

#include <stdio.h>
#include <xil_printf.h>

/*
ISC License (ISC)

Copyright 2021 Jason Nguyen

Permission to use, copy, modify, and/or distribute this software for any purpose with or without fee is hereby granted, provided that the above copyright notice and this permission notice appear in all copies.

https://github.com/jnguyen1098/seethe

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
*/


#define USE_XIL_PRINTF

#ifdef USE_XIL_PRINTF
#define printf xil_printf
#endif


/* Default level */
#ifndef LOG_LEVEL
    #define LOG_LEVEL   LEVEL_WARNING
#endif

/* Colour customization */
#define DEBUG_COLOUR    ""
#define INFO_COLOUR     "\x1B[36m"
#define NOTICE_COLOUR   "\x1B[32;1m"
#define WARNING_COLOUR  "\x1B[33m"
#define ERROR_COLOUR    "\x1B[31m"
#define CRITICAL_COLOUR "\x1B[41;1m"


/* Do not change this. */
#define RESET_COLOUR    "\x1B[0m"

/* Formatting prefs. */
#define MSG_ENDING      "\r\n"
#define TIME_FORMAT     "%T"
#define BORDER          "-"

/* Enabler flags */

#ifndef DISPLAY_COLOUR
#define DISPLAY_COLOUR  1
#endif
#ifndef DISPLAY_LEVEL
#define DISPLAY_LEVEL   1
#endif
#ifndef DISPLAY_FUNC
#define DISPLAY_FUNC    0
#endif
#ifndef DISPLAY_FILE
#define DISPLAY_FILE    0
#endif
#ifndef DISPLAY_LINE
#define DISPLAY_LINE    0
#endif
#ifndef DISPLAY_BORDER
#define DISPLAY_BORDER  0
#endif

#define DISPLAY_MESSAGE 1
#define DISPLAY_ENDING  1
#define DISPLAY_RESET   DISPLAY_COLOUR


/* Log to screen */
#define emit_log_SEETHE(colour, level, file, func, line, ...) do {                         \
                                                                                    \
                                                                                    \
    /* enable colour */                                                             \
    printf("%s", DISPLAY_COLOUR ? colour : "");                                     \
                                                                                    \
    /* display the level */                                                         \
    printf("%10s%s", DISPLAY_LEVEL ? level : "", DISPLAY_LEVEL ? " " : "");         \
                                                                                    \
    /* display the function doing the logging */                                    \
    printf("%s%s", DISPLAY_FUNC ? func : "", DISPLAY_FUNC ? " " : "");              \
                                                                                    \
    /* display the file and/or the line number */                                   \
/*    printf(                                                                         \
        "%s%s%s%.d%s%s",                                                            \
        DISPLAY_FUNC && (DISPLAY_FILE || DISPLAY_LINE) ? "(" : "",                  \
        DISPLAY_FILE ? file : "",                                                   \
        DISPLAY_FILE && DISPLAY_LINE ? ":" : "",                                    \
        DISPLAY_LINE ? line : 0,                                                    \
        DISPLAY_FUNC && (DISPLAY_FILE || DISPLAY_LINE) ? ") " : "",                 \
        !DISPLAY_FUNC && (DISPLAY_FILE || DISPLAY_LINE) ? " " : ""                  \
    );                                                                              \
       */                                                                             \
    /* display message border */                                                    \
    printf("%s%s", DISPLAY_BORDER ? BORDER : "", DISPLAY_BORDER ? " " : "");        \
                                                                                    \
    /* display the callee's message */                                              \
    if (DISPLAY_MESSAGE) printf(__VA_ARGS__);                                       \
    /* reset the colour */                                                          \
    printf("%s", DISPLAY_RESET ? RESET_COLOUR : "");                                \
                                                                                    \
    /* add the message ending (usually '\n') */                                     \
    printf("%s", DISPLAY_ENDING ? MSG_ENDING : "");                                 \
                                                                                    \
                                                                                    \
} while (0)



#define emit_log(colour, level, file, func, line, ...) do{ 					\
		emit_log_SEETHE(colour, level, file, func, line,  __VA_ARGS__);		\
	/*	write_comms_log(colour, level, file, func, line,  __VA_ARGS__);	*/	\
} while (0)


/* Level enum */
#define LEVEL_DEBUG       0
#define LEVEL_INFO        1
#define LEVEL_NOTICE      2
#define LEVEL_WARNING     3
#define LEVEL_ERROR       4
#define LEVEL_CRITICAL    5
#define LEVEL_SILENT      6


/* DEBUG LOG */
#define log_debug(...) do {                                                             \
    if (LOG_LEVEL == LEVEL_DEBUG) {                                                       \
        emit_log(                                                                   \
            DEBUG_COLOUR, "[DEBUG]", __FILE__, __func__, __LINE__, __VA_ARGS__      \
        );                                                                          \
    }                                                                               \
} while (0)

/* INFO LOG */
#define log_info(...) do {                                                              \
    if (LOG_LEVEL <= LEVEL_INFO) {                                                        \
        emit_log(                                                                   \
            INFO_COLOUR, "[INFO]", __FILE__, __func__, __LINE__, __VA_ARGS__        \
        );                                                                          \
    }                                                                               \
} while (0)

/* NOTICE LOG */
#define log_notice(...) do {                                                            \
    if (LOG_LEVEL <= LEVEL_NOTICE) {                                                      \
        emit_log(                                                                   \
            NOTICE_COLOUR, "[NOTICE]", __FILE__, __func__, __LINE__, __VA_ARGS__    \
        );                                                                          \
    }                                                                               \
} while (0)

/* WARNING LOG */
#define log_warning(...) do {                                                           \
    if (LOG_LEVEL <= LEVEL_WARNING) {                                                     \
        emit_log(                                                                   \
            WARNING_COLOUR, "[WARNING]", __FILE__, __func__, __LINE__, __VA_ARGS__  \
        );                                                                          \
    }                                                                               \
} while (0)

/* ERROR LOG */
#define log_error(...) do {                                                             \
    if (LOG_LEVEL <= LEVEL_ERROR) {                                                       \
        emit_log(                                                                   \
            ERROR_COLOUR, "[ERROR]", __FILE__, __func__, __LINE__, __VA_ARGS__      \
        );                                                                          \
    }                                                                               \
} while (0)

/* CRITICAL LOG */
#define log_critical(...) do {                                                          \
    if (LOG_LEVEL <= LEVEL_CRITICAL) {                                                    \
        emit_log(                                                                   \
            CRITICAL_COLOUR, "[CRITICAL]", __FILE__, __func__, __LINE__, __VA_ARGS__\
        );                                                                          \
    }                                                                               \
} while (0)


#endif // seethe.h
