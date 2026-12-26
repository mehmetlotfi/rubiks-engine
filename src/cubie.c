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

#include "cubie.h"
#include "string.h"

static const Cubie BASE_MOVES [6] = {
	{ { UBR , URF , UFL , ULB , DFR , DLF , DBL , DRB } , { 0 , 0 , 0 , 0 , 0 , 0 , 0 , 0 } ,
		{ UB , UR , UF , UL , DR , DF , DL , DB , FR , FL , BL , BR } , { 0 } } ,
	{ { DFR , UFL , ULB , URF , DRB , DLF , DBL , UBR } , { 2 , 0 , 0 , 1 , 1 , 0 , 0 , 2 } ,
		{ FR , UF , UL , UB , BR , DF , DL , DB , DR , FL , BL , UR } , { 0 } } ,
	{ { UFL , DLF , ULB , UBR , URF , DFR , DBL , DRB } , { 1 , 2 , 0 , 0 , 2 , 1 , 0 , 0 } ,
		{ UR , FL , UL , UB , DR , FR , DL , DB , UF , DF , BL , BR } ,
		{ 0 , 1 , 0 , 0 , 0 , 1 , 0 , 0 , 1 , 1 , 0 , 0 } } ,
	{ { URF , UFL , ULB , UBR , DLF , DBL , DRB , DFR } , { 0 , 0 , 0 , 0 , 0 , 0 , 0 , 0 } ,
		{ UR , UF , UL , UB , DF , DL , DB , DR , FR , FL , BL , BR } , { 0 } } ,
	{ { URF , ULB , DBL , UBR , DFR , UFL , DLF , DRB } , { 0 , 1 , 2 , 0 , 0 , 2 , 1 , 0 } ,
		{ UR , UF , BL , UB , DR , DF , FL , DB , FR , UL , DL , BR } , { 0 } } ,
	{ { URF , UFL , UBR , DRB , DFR , DLF , ULB , DBL } , { 0 , 0 , 1 , 2 , 0 , 0 , 2 , 1 } ,
		{ UR , UF , UL , BR , DR , DF , DL , BL , FR , FL , UB , DB } ,
		{ 0 , 0 , 0 , 1 , 0 , 0 , 0 , 1 , 0 , 0 , 1 , 1 } }
};

static Cubie ALL_MOVES [N_MOVES];
static bool moves_ready = false;

void cubie_identity (Cubie * c)
{
	for (int i = 0; i < N_CORNERS; i++)
	{
		c -> cp [i] = (uint8_t) i;
		c -> co [i] = 0;
	}
	for (int i = 0; i < N_EDGES; i++)
	{
		c -> ep [i] = (uint8_t) i;
		c -> eo [i] = 0;
	}
}

void cubie_apply (const Cubie * a , const Cubie * b , Cubie * out)
{
	Cubie r;
	for (int i = 0; i < N_CORNERS; i++)
	{
		r.cp [i] = a -> cp [b -> cp [i]];
		r.co [i] = (uint8_t)((a -> co [b -> cp [i]] + b -> co [i]) % 3);
	}
	for (int i = 0; i < N_EDGES; i++)
	{
		r.ep [i] = a -> ep [b -> ep [i]];
		r.eo [i] = (uint8_t)((a -> eo [b -> ep [i]] + b -> eo [i]) % 2);
	}
	*out = r;
}

void cubie_init (void)
{
	if (moves_ready) return;
	for (int f = 0; f < N_FACES; f++)
	{
		ALL_MOVES [f * 3] = BASE_MOVES [f];
		cubie_apply (&ALL_MOVES [f * 3] , &BASE_MOVES [f] , &ALL_MOVES [f * 3 + 1]);
		cubie_apply (&ALL_MOVES [f * 3 + 1] , &BASE_MOVES [f] , &ALL_MOVES [f * 3 + 2]);
	}
	moves_ready = true;
}

const Cubie * cubie_move (Move m)
{
	return &ALL_MOVES [m];
}

void cubie_do_move (Cubie * c , Move m)
{
	cubie_apply (c , &ALL_MOVES [m] , c);
}

void cubie_do_moves (Cubie * c , const Move * m , size_t n)
{
	for (size_t i = 0; i < n; i++) cubie_do_move (c , m [i]);
}

void cubie_inverse (const Cubie * c , Cubie * out)
{
	Cubie r;
	for (int i = 0; i < N_CORNERS; i++)
	{
		r.cp [c -> cp [i]] = (uint8_t) i;
		r.co [c -> cp [i]] = (uint8_t)((3 - c -> co [i]) % 3);
	}
	for (int i = 0; i < N_EDGES; i++)
	{
		r.ep [c -> ep [i]] = (uint8_t) i;
		r.eo [c -> ep [i]] = c -> eo [i];
	}
	*out = r;
}

bool cubie_equal (const Cubie * a , const Cubie * b)
{
	return memcmp (a , b , sizeof (*a)) == 0;
}

bool cubie_is_solved (const Cubie * c)
{
	Cubie id;
	cubie_identity (&id);
	return cubie_equal (c , &id);
}

static int perm_parity (const uint8_t * p , int n)
{
	int inv = 0;
	for (int i = 0; i < n; i++)
		for (int j = i + 1; j < n; j++)
			if (p [i] > p [j]) inv++;
	return inv & 1;
}

int cubie_corner_parity (const Cubie * c)
{
	return perm_parity (c -> cp , N_CORNERS);
}
int cubie_edge_parity (const Cubie * c)
{
	return perm_parity (c -> ep , N_EDGES);
}

CubieError cubie_verify (const Cubie * c)
{
	int seen [N_EDGES] = { 0 };
	for (int i = 0; i < N_EDGES; i++)
	{
		if (c -> ep [i] >= N_EDGES) return CUBIE_DUP_EDGE;
		seen [c -> ep [i]]++;
	}
	for (int i = 0; i < N_EDGES; i++) if (seen [i] != 1) return CUBIE_DUP_EDGE;
	int sum = 0;
	for (int i = 0; i < N_EDGES; i++) sum += c -> eo [i];
	if (sum % 2 != 0) return CUBIE_FLIP;
	int cs [N_CORNERS] = { 0 };
	for (int i = 0; i < N_CORNERS; i++)
	{
		if (c -> cp [i] >= N_CORNERS) return CUBIE_DUP_CORNER;
		cs [c -> cp [i]]++;
	}
	for (int i = 0; i < N_CORNERS; i++) if (cs [i] != 1) return CUBIE_DUP_CORNER;
	sum = 0;
	for (int i = 0; i < N_CORNERS; i++) sum += c -> co [i];
	if (sum % 3 != 0) return CUBIE_TWIST;
	if (cubie_corner_parity (c) != cubie_edge_parity (c)) return CUBIE_PARITY;
	return CUBIE_OK;
}

uint64_t rng_next (uint64_t * rng)
{
	uint64_t x = *rng ? *rng : 0x9E3779B97F4A7C15ULL;
	x ^= x >> 12;
	x ^= x << 25;
	x ^= x >> 27;
	*rng = x;
	return x * 0x2545F4914F6CDD1DULL;
}

static void shuffle (uint8_t * a , int n , uint64_t * rng)
{
	for (int i = 0; i < n; i++) a [i] = (uint8_t) i;
	for (int i = n - 1; i > 0; i--)
	{
		int j = (int)(rng_next (rng) % (uint64_t)(i + 1));
		uint8_t t = a [i];
		a [i] = a [j];
		a [j] = t;
	}
}

void cubie_random (Cubie * c , uint64_t * rng)
{
	shuffle (c -> cp , N_CORNERS , rng);
	shuffle (c -> ep , N_EDGES , rng);
	if (cubie_corner_parity (c) != cubie_edge_parity (c))
	{
		uint8_t t = c -> ep [0];
		c -> ep [0] = c -> ep [1];
		c -> ep [1] = t;
	}
	int sum = 0;
	for (int i = 0; i < N_CORNERS - 1; i++)
	{
		c -> co [i] = (uint8_t)(rng_next (rng) % 3);
		sum += c -> co [i];
	}
	c -> co [N_CORNERS - 1] = (uint8_t)((3 - sum % 3) % 3);
	sum = 0;
	for (int i = 0; i < N_EDGES - 1; i++)
	{
		c -> eo [i] = (uint8_t)(rng_next (rng) & 1);
		sum += c -> eo [i];
	}
	c -> eo [N_EDGES - 1] = (uint8_t)(sum & 1);
}
