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

#include "strbuf.h"
#include "stdarg.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

#define STRBUF_MIN_CAP 64

void strbuf_init (StrBuf * sb)
{
	sb -> cap = STRBUF_MIN_CAP;
	sb -> len = 0;
	sb -> failed = false;
	sb -> data = malloc (sb -> cap);
	if (sb -> data == NULL)
	{
		sb -> cap = 0;
		sb -> failed = true;
		return;
	}
	sb -> data [0] = '\0';
}

void strbuf_free (StrBuf * sb)
{
	free (sb -> data);
	sb -> data = NULL;
	sb -> len = sb -> cap = 0;
}

static bool reserve (StrBuf * sb , size_t extra)
{
	if (sb -> failed) return false;
	size_t need = sb -> len + extra + 1;
	if (need <= sb -> cap) return true;
	size_t cap = sb -> cap ? sb -> cap : STRBUF_MIN_CAP;
	while (cap < need) cap *= 2;
	char * p = realloc (sb -> data , cap);
	if (p == NULL)
	{
		sb -> failed = true;
		return false;
	}
	sb -> data = p;
	sb -> cap = cap;
	return true;
}

void strbuf_append (StrBuf * sb , const char * s , size_t n)
{
	if (!reserve (sb , n)) return;
	memcpy (sb -> data + sb -> len , s , n);
	sb -> len += n;
	sb -> data [sb -> len] = '\0';
}

void strbuf_puts (StrBuf * sb , const char * s)
{
	strbuf_append (sb , s , strlen (s));
}

void strbuf_putc (StrBuf * sb , char c)
{
	strbuf_append (sb , &c , 1);
}

void strbuf_printf (StrBuf * sb , const char * fmt , ...)
{
	va_list ap;
	va_start (ap , fmt);
	int n = vsnprintf (NULL , 0 , fmt , ap);
	va_end (ap);
	if (n < 0 || !reserve (sb , (size_t) n)) return;
	va_start (ap , fmt);
	vsnprintf (sb -> data + sb -> len , (size_t) n + 1 , fmt , ap);
	va_end (ap);
	sb -> len += (size_t) n;
}

void strbuf_put_json_string (StrBuf * sb , const char * s)
{
	strbuf_putc (sb , '"');
	for (const unsigned char * p = (const unsigned char *) s; *p; p++)
	{
		switch (*p)
		{
			case '"': strbuf_puts (sb , "\\\"");
				break;
			case '\\': strbuf_puts (sb , "\\\\");
				break;
			case '\n': strbuf_puts (sb , "\\n");
				break;
			case '\r': strbuf_puts (sb , "\\r");
				break;
			case '\t': strbuf_puts (sb , "\\t");
				break;
			default:
				if (*p < 0x20) strbuf_printf (sb , "\\u%04x" , *p);
				else strbuf_putc (sb , (char)*p);
		}
	}
	strbuf_putc (sb , '"');
}

bool strbuf_ok (const StrBuf * sb)
{
	return !sb -> failed;
}
