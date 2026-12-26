/*
 *  rubiks-engine - A standalone Rubik’s Cube solving engine that provides a simple API for external applications to solve 3×3×3 cubes.
 *
 *  Copyright (C) 2026  Mehmet Lotfi
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef RUBIKS_STRBUF_H
#define RUBIKS_STRBUF_H

#include "common.h"

typedef struct
{
	char * data;
	size_t len;
	size_t cap;
	bool failed;
} StrBuf;

void strbuf_init (StrBuf * sb);

void strbuf_free (StrBuf * sb);

void strbuf_append (StrBuf * sb , const char * s , size_t n);
void strbuf_puts (StrBuf * sb , const char * s);
void strbuf_putc (StrBuf * sb , char c);

void strbuf_printf (StrBuf * sb , const char * fmt , ...)
#if defined(__GNUC__)
__attribute__ ((format (printf , 2 , 3)))
#endif
;

void strbuf_put_json_string (StrBuf * sb , const char * s);

bool strbuf_ok (const StrBuf * sb);

#endif
