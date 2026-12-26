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

#include "symmetry.h"
#include "facelet.h"
#include "moves.h"
#include "pthread.h"
#include "string.h"

static const int NORMAL [6] [3] = { { 0 , 1 , 0 } , { 1 , 0 , 0 } , { 0 , 0 , 1 } , { 0 , -1 , 0 } , { -1 , 0 , 0 } , { 0 , 0 , -1 } };

static void facelet_pos (int i , int pos [3])
{
	int f = i / 9 , r = (i % 9) / 3 , c = i % 3;
	switch (f)
	{
		case 0: pos [0] = c - 1;
			pos [1] = 1;
			pos [2] = r - 1;
			break;
		case 1: pos [0] = 1;
			pos [1] = 1 - r;
			pos [2] = 1 - c;
			break;
		case 2: pos [0] = c - 1;
			pos [1] = 1 - r;
			pos [2] = 1;
			break;
		case 3: pos [0] = c - 1;
			pos [1] = -1;
			pos [2] = 1 - r;
			break;
		case 4: pos [0] = -1;
			pos [1] = 1 - r;
			pos [2] = c - 1;
			break;
		default: pos [0] = 1 - c;
			pos [1] = 1 - r;
			pos [2] = -1;
			break;
	}
}

static int face_index_of_normal (const int n [3])
{
	for (int f = 0; f < 6; f++)
		if (NORMAL [f] [0] == n [0] && NORMAL [f] [1] == n [1] && NORMAL [f] [2] == n [2]) return f;
	return 0;
}

static int g_dest [54];
static int g_face [6];
static int g_face_inv [6];
static pthread_once_t g_once = PTHREAD_ONCE_INIT;

static void init_once (void)
{
	int pos [54] [3] , nrm [54] [3];
	for (int i = 0; i < 54; i++)
	{
		facelet_pos (i , pos [i]);
		memcpy (nrm [i] , NORMAL [i / 9] , sizeof nrm [i]);
	}
	for (int i = 0; i < 54; i++)
	{
		int p [3] = { pos [i] [2] , pos [i] [0] , pos [i] [1] };
		int n [3] = { nrm [i] [2] , nrm [i] [0] , nrm [i] [1] };
		g_dest [i] = 0;
		for (int j = 0; j < 54; j++)
			if (!memcmp (pos [j] , p , sizeof p) && !memcmp (nrm [j] , n , sizeof n))
			{
				g_dest [i] = j;
				break;
			}
	}
	for (int f = 0; f < 6; f++)
	{
		int n [3] = { NORMAL [f] [2] , NORMAL [f] [0] , NORMAL [f] [1] };
		g_face [f] = face_index_of_normal (n);
		g_face_inv [g_face [f]] = f;
	}
}

static const char FACE_LETTER [6] = { 'U' , 'R' , 'F' , 'D' , 'L' , 'B' };

static int letter_index (char ch)
{
	for (int f = 0; f < 6; f++) if (FACE_LETTER [f] == ch) return f;
	return 0;
}

static void rotate_once (Cubie * c)
{
	char in [56] , out [56];
	facelet_from_cubie (c , in);
	for (int i = 0; i < 54; i++) out [g_dest [i]] = FACE_LETTER [g_face [letter_index (in [i])]];
	out [54] = '\0';
	Cubie r;
	if (facelet_parse (out , &r , NULL , NULL , 0) == FL_OK) *c = r;
}

void variant_cube (const Cubie * c , int v , Cubie * out)
{
	pthread_once (&g_once , init_once);
	Cubie t = *c;
	for (int k = 0; k < v / 2; k++) rotate_once (&t);
	if (v & 1) cubie_inverse (&t , out);
	else *out = t;
}

void variant_solution (int v , const Move * in , int len , Move * out)
{
	pthread_once (&g_once , init_once);
	Move tmp [MAX_SOLUTION];
	if (len > MAX_SOLUTION) len = MAX_SOLUTION;
	if (v & 1) moves_invert (in , (size_t) len , tmp);
	else memcpy (tmp , in , (size_t) len);
	int rot = v / 2;
	for (int i = 0; i < len; i++)
	{
		int face = MOVE_FACE (tmp [i]) , power = tmp [i] % 3;
		for (int k = 0; k < rot; k++) face = g_face_inv [face];
		out [i] = (Move)(face * 3 + power);
	}
}
