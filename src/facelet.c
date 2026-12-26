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

#include "facelet.h"
#include "ctype.h"
#include "stdio.h"
#include "string.h"

#define S(face, n) ((face) * 9 + (n) - 1)
#define U FACE_U
#define R FACE_R
#define F FACE_F
#define D FACE_D
#define L FACE_L
#define B FACE_B

static const int CORNER_FACELET [N_CORNERS] [3] = {
	{ S (U , 9) , S (R , 1) , S (F , 3) } , { S (U , 7) , S (F , 1) , S (L , 3) } ,
	{ S (U , 1) , S (L , 1) , S (B , 3) } , { S (U , 3) , S (B , 1) , S (R , 3) } ,
	{ S (D , 3) , S (F , 9) , S (R , 7) } , { S (D , 1) , S (L , 9) , S (F , 7) } ,
	{ S (D , 7) , S (B , 9) , S (L , 7) } , { S (D , 9) , S (R , 9) , S (B , 7) }
};

static const int EDGE_FACELET [N_EDGES] [2] = {
	{ S (U , 6) , S (R , 2) } , { S (U , 8) , S (F , 2) } , { S (U , 4) , S (L , 2) } , { S (U , 2) , S (B , 2) } ,
	{ S (D , 6) , S (R , 8) } , { S (D , 2) , S (F , 8) } , { S (D , 4) , S (L , 8) } , { S (D , 8) , S (B , 8) } ,
	{ S (F , 6) , S (R , 4) } , { S (F , 4) , S (L , 6) } , { S (B , 6) , S (L , 4) } , { S (B , 4) , S (R , 6) }
};

static const int CORNER_COLOR [N_CORNERS] [3] = {
	{ U , R , F } , { U , F , L } , { U , L , B } , { U , B , R } ,
	{ D , F , R } , { D , L , F } , { D , B , L } , { D , R , B }
};
static const int EDGE_COLOR [N_EDGES] [2] = {
	{ U , R } , { U , F } , { U , L } , { U , B } , { D , R } , { D , F } ,
	{ D , L } , { D , B } , { F , R } , { F , L } , { B , L } , { B , R }
};

#undef U
#undef R
#undef F
#undef D
#undef L
#undef B

static const char FACE_LETTERS [] = "URFDLB";
static const int CENTER [N_FACES] = { 4 , 13 , 22 , 31 , 40 , 49 };

const char * facelet_error_code (FaceletError e)
{
	switch (e)
	{
		case FL_OK: return "ok";
		case FL_BAD_LENGTH: return "bad_length";
		case FL_BAD_CENTERS: return "bad_centers";
		case FL_BAD_COUNTS: return "bad_counts";
		case FL_BAD_PIECE: return "bad_piece";
		case FL_DUP_PIECE: return "duplicate_piece";
		case FL_FLIP: return "flipped_edge";
		case FL_TWIST: return "twisted_corner";
		case FL_PARITY: return "parity";
	}
	return "unknown";
}

static FaceletError fail (FaceletError e , char * msg , size_t n , const char * text)
{
	if (msg != NULL && n > 0) snprintf (msg , n , "%s" , text);
	return e;
}

static FaceletError normalise (const char * text , int face_of [N_FACELETS] ,
char * msg , size_t n)
{
	char sym [N_FACELETS + 1];
	size_t len = 0;
	for (const char * p = text; *p != '\0'; p++)
	{
		if (isspace ((unsigned char)*p)) continue;
		if (len >= N_FACELETS)
		{
			len++;
			break;
		}
		sym [len++] = (char) toupper ((unsigned char)*p);
	}
	if (len != N_FACELETS)
		return fail (FL_BAD_LENGTH , msg , n ,
		"the cube needs exactly 54 stickers (6 faces x 9, order U R F D L B)");
	int owner [256];
	for (int i = 0; i < 256; i++) owner [i] = -1;
	for (int f = 0; f < N_FACES; f++)
	{
		unsigned char c = (unsigned char) sym [CENTER [f]];
		if (owner [c] != -1)
			return fail (FL_BAD_CENTERS , msg , n ,
			"two faces have the same centre colour; the six centres must differ");
		owner [c] = f;
	}
	int count [N_FACES] = { 0 };
	for (int i = 0; i < N_FACELETS; i++)
	{
		int f = owner [(unsigned char) sym [i]];
		if (f < 0)
			return fail (FL_BAD_COUNTS , msg , n ,
			"more than six different colours are used");
		face_of [i] = f;
		count [f]++;
	}
	for (int f = 0; f < N_FACES; f++)
	{
		if (count [f] != 9)
		{
			char buf [120];
			snprintf (buf , sizeof (buf) ,
			"each colour must appear exactly 9 times; the %c colour appears %d times" ,
			FACE_LETTERS [f] , count [f]);
			return fail (FL_BAD_COUNTS , msg , n , buf);
		}
	}
	return FL_OK;
}

static FaceletError pieces_from_faces (const int face_of [N_FACELETS] , Cubie * c ,
char * msg , size_t n)
{
	for (int i = 0; i < N_CORNERS; i++)
	{
		const int * fl = CORNER_FACELET [i];
		int ori;
		for (ori = 0; ori < 3; ori++)
			if (face_of [fl [ori]] == FACE_U || face_of [fl [ori]] == FACE_D) break;
		bool found = false;
		if (ori < 3)
		{
			int col1 = face_of [fl [(ori + 1) % 3]];
			int col2 = face_of [fl [(ori + 2) % 3]];
			for (int j = 0; j < N_CORNERS && !found; j++)
			{
				if (col1 == CORNER_COLOR [j] [1] && col2 == CORNER_COLOR [j] [2] &&
				face_of [fl [ori]] == CORNER_COLOR [j] [0])
				{
					c -> cp [i] = (uint8_t) j;
					c -> co [i] = (uint8_t) ori;
					found = true;
				}
			}
		}
		if (!found)
		{
			char buf [120];
			snprintf (buf , sizeof (buf) ,
			"corner slot %d shows a colour combination that no real corner has" , i + 1);
			return fail (FL_BAD_PIECE , msg , n , buf);
		}
	}
	for (int i = 0; i < N_EDGES; i++)
	{
		int a = face_of [EDGE_FACELET [i] [0]] , b = face_of [EDGE_FACELET [i] [1]];
		bool found = false;
		for (int j = 0; j < N_EDGES && !found; j++)
		{
			if (a == EDGE_COLOR [j] [0] && b == EDGE_COLOR [j] [1])
			{
				c -> ep [i] = (uint8_t) j;
				c -> eo [i] = 0;
				found = true;
			}
			else if (a == EDGE_COLOR [j] [1] && b == EDGE_COLOR [j] [0])
			{
				c -> ep [i] = (uint8_t) j;
				c -> eo [i] = 1;
				found = true;
			}
		}
		if (!found)
		{
			char buf [120];
			snprintf (buf , sizeof (buf) ,
			"edge slot %d shows a colour pair that no real edge has" , i + 1);
			return fail (FL_BAD_PIECE , msg , n , buf);
		}
	}
	return FL_OK;
}

FaceletError facelet_parse (const char * text , Cubie * cube , char * normalised ,
char * message , size_t message_size)
{
	int face_of [N_FACELETS];
	Cubie c;
	FaceletError e = normalise (text , face_of , message , message_size);
	if (e != FL_OK) return e;
	e = pieces_from_faces (face_of , &c , message , message_size);
	if (e != FL_OK) return e;
	switch (cubie_verify (&c))
	{
		case CUBIE_OK: break;
		case CUBIE_DUP_EDGE:
		case CUBIE_DUP_CORNER:
			return fail (FL_DUP_PIECE , message , message_size ,
			"the same piece appears twice (some colours are placed impossibly)");
		case CUBIE_FLIP:
			return fail (FL_FLIP , message , message_size ,
			"one edge is flipped in place: this cube cannot be solved by turning faces");
		case CUBIE_TWIST:
			return fail (FL_TWIST , message , message_size ,
			"one corner is twisted in place: this cube cannot be solved by turning faces");
		case CUBIE_PARITY:
			return fail (FL_PARITY , message , message_size ,
			"two pieces are swapped: this cube cannot be solved by turning faces");
	}
	if (cube != NULL) *cube = c;
	if (normalised != NULL) facelet_from_cubie (&c , normalised);
	return FL_OK;
}

void facelet_from_cubie (const Cubie * c , char * out)
{
	int face_of [N_FACELETS];
	for (int f = 0; f < N_FACES; f++)
		for (int k = 0; k < 9; k++) face_of [f * 9 + k] = f;
	for (int i = 0; i < N_CORNERS; i++)
		for (int n = 0; n < 3; n++)
			face_of [CORNER_FACELET [i] [(n + c -> co [i]) % 3]] = CORNER_COLOR [c -> cp [i]] [n];
	for (int i = 0; i < N_EDGES; i++)
		for (int n = 0; n < 2; n++)
			face_of [EDGE_FACELET [i] [(n + c -> eo [i]) % 2]] = EDGE_COLOR [c -> ep [i]] [n];
	for (int i = 0; i < N_FACELETS; i++) out [i] = FACE_LETTERS [face_of [i]];
	out [N_FACELETS] = '\0';
}
