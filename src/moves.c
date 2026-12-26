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

#include "moves.h"
#include "stdio.h"
#include "string.h"

static const char FACE_LETTERS [] = "URFDLB";

static const char * const NAMES [N_MOVES] = {
	"U" , "U2" , "U'" , "R" , "R2" , "R'" , "F" , "F2" , "F'" ,
	"D" , "D2" , "D'" , "L" , "L2" , "L'" , "B" , "B2" , "B'"
};

const char * move_name (Move m)
{
	return m < N_MOVES ? NAMES [m] : "?";
}

Move move_inverse (Move m)
{
	int face = MOVE_FACE (m) , off = m % 3;
	return (Move)(face * 3 + (2 - off));
}

static void set_err (char * err , size_t n , const char * fmt , const char * arg)
{
	if (err != NULL && n > 0) snprintf (err , n , fmt , arg);
}

Result moves_parse (const char * text , Move * out , size_t cap , size_t * n ,
char * err , size_t err_size)
{
	size_t count = 0;
	const char * p = text;
	while (*p != '\0')
	{
		while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' ||
		*p == ',' || *p == '(' || *p == ')' || *p == '+')
			p++;
		if (*p == '\0') break;
		const char * face = strchr (FACE_LETTERS , *p);
		if (*p == '\0' || face == NULL)
		{
			char tok [8] = { *p , 0 };
			set_err (err , err_size , "unknown move '%s' (use U R F D L B with optional ' or 2)" , tok);
			return RS_ERR_ARG;
		}
		int f = (int)(face - FACE_LETTERS);
		p++;
		int power = 1;
		if (*p == '1')
		{
			p++;
		}
		else if (*p == '2')
		{
			power = 2;
			p++;
		}
		else if (*p == '3')
		{
			power = 3;
			p++;
		}
		if (*p == '\'')
		{
			if (power == 1) power = 3;
			else if (power == 3) power = 1;
			p++;
		}
		if (*p != '\0' && strchr (" \t\n\r,()+" , *p) == NULL)
		{
			char tok [8] = { *p , 0 };
			set_err (err , err_size , "unexpected '%s' in the move sequence" , tok);
			return RS_ERR_ARG;
		}
		if (count >= cap)
		{
			set_err (err , err_size , "too many moves (limit %s)" , "reached");
			return RS_ERR_ARG;
		}
		out [count++] = MAKE_MOVE (f , power);
	}
	*n = count;
	return RS_OK;
}

void moves_format (StrBuf * sb , const Move * m , size_t n)
{
	for (size_t i = 0; i < n; i++)
	{
		if (i > 0) strbuf_putc (sb , ' ');
		strbuf_puts (sb , move_name (m [i]));
	}
}

void moves_invert (const Move * in , size_t n , Move * out)
{
	for (size_t i = 0; i < n; i++) out [n - 1 - i] = move_inverse (in [i]);
}
