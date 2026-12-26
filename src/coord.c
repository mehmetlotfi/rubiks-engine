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

#include "coord.h"
#include "string.h"

int perm_rank (const uint8_t * p , int n)
{
	int r = 0;
	for (int i = 0; i < n - 1; i++)
	{
		int c = 0;
		for (int j = i + 1; j < n; j++) if (p [j] < p [i]) c++;
		r = r * (n - i) + c;
	}
	return r;
}

void perm_unrank (int rank , uint8_t * p , int n)
{
	int digit [8] = { 0 };
	for (int i = n - 2; i >= 0; i--)
	{
		digit [i] = rank % (n - i);
		rank /= (n - i);
	}
	uint8_t avail [8];
	for (int i = 0; i < n; i++) avail [i] = (uint8_t) i;
	int left = n;
	for (int i = 0; i < n; i++)
	{
		int d = digit [i];
		p [i] = avail [d];
		for (int k = d; k < left - 1; k++) avail [k] = avail [k + 1];
		left--;
	}
}

int coord_twist (const Cubie * c)
{
	int v = 0;
	for (int i = 0; i < N_CORNERS - 1; i++) v = 3 * v + c -> co [i];
	return v;
}

void coord_set_twist (Cubie * c , int v)
{
	int sum = 0;
	for (int i = N_CORNERS - 2; i >= 0; i--)
	{
		c -> co [i] = (uint8_t)(v % 3);
		sum += c -> co [i];
		v /= 3;
	}
	c -> co [N_CORNERS - 1] = (uint8_t)((3 - sum % 3) % 3);
}

int coord_flip (const Cubie * c)
{
	int v = 0;
	for (int i = 0; i < N_EDGES - 1; i++) v = 2 * v + c -> eo [i];
	return v;
}

void coord_set_flip (Cubie * c , int v)
{
	int sum = 0;
	for (int i = N_EDGES - 2; i >= 0; i--)
	{
		c -> eo [i] = (uint8_t)(v % 2);
		sum += c -> eo [i];
		v /= 2;
	}
	c -> eo [N_EDGES - 1] = (uint8_t)(sum % 2);
}

static int binom [13] [13];
static bool binom_ready = false;

static void init_binom (void)
{
	if (binom_ready) return;
	for (int n = 0; n < 13; n++)
	{
		binom [n] [0] = 1;
		for (int k = 1; k < 13; k++)
			binom [n] [k] = (n == 0) ? 0 : binom [n - 1] [k - 1] + binom [n - 1] [k];
	}
	binom_ready = true;
}

int coord_slice (const Cubie * c)
{
	init_binom ();
	int a = 0 , k = 0;
	for (int slot = N_EDGES - 1; slot >= 0; slot--)
		if (c -> ep [slot] >= FR) a += binom [N_EDGES - 1 - slot] [++k];
	return a;
}

void coord_set_slice (Cubie * c , int v)
{
	init_binom ();
	bool middle [N_EDGES] = { false };
	for (int k = 4; k >= 1; k--)
	{
		int n = k - 1;
		while (binom [n + 1] [k] <= v) n++;
		v -= binom [n] [k];
		middle [N_EDGES - 1 - n] = true;
	}
	uint8_t next_mid = FR , next_other = UR;
	for (int slot = 0; slot < N_EDGES; slot++)
		c -> ep [slot] = middle [slot] ? next_mid++ : next_other++;
}

int coord_cperm (const Cubie * c)
{
	return perm_rank (c -> cp , N_CORNERS);
}
void coord_set_cperm (Cubie * c , int v)
{
	perm_unrank (v , c -> cp , N_CORNERS);
}

int coord_ep8 (const Cubie * c)
{
	return perm_rank (c -> ep , 8);
}
void coord_set_ep8 (Cubie * c , int v)
{
	perm_unrank (v , c -> ep , 8);
	for (int i = 8; i < N_EDGES; i++) c -> ep [i] = (uint8_t) i;
}

int coord_slice_perm (const Cubie * c)
{
	uint8_t p [4];
	for (int i = 0; i < 4; i++) p [i] = (uint8_t)(c -> ep [8 + i] - 8);
	return perm_rank (p , 4);
}

void coord_set_slice_perm (Cubie * c , int v)
{
	uint8_t p [4];
	perm_unrank (v , p , 4);
	for (int i = 0; i < 8; i++) c -> ep [i] = (uint8_t) i;
	for (int i = 0; i < 4; i++) c -> ep [8 + i] = (uint8_t)(p [i] + 8);
}
