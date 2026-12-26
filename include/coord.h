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

#ifndef RUBIKS_COORD_H
#define RUBIKS_COORD_H

#include "common.h"
#include "cubie.h"

#define N_TWIST       2187
#define N_FLIP        2048
#define N_SLICE       495
#define N_PERM8       40320
#define N_SLICE_PERM  24

int coord_twist (const Cubie * c);
void coord_set_twist (Cubie * c , int v);

int coord_flip (const Cubie * c);
void coord_set_flip (Cubie * c , int v);

int coord_slice (const Cubie * c);
void coord_set_slice (Cubie * c , int v);

int coord_cperm (const Cubie * c);
void coord_set_cperm (Cubie * c , int v);

int coord_ep8 (const Cubie * c);
void coord_set_ep8 (Cubie * c , int v);

int coord_slice_perm (const Cubie * c);
void coord_set_slice_perm (Cubie * c , int v);

int perm_rank (const uint8_t * p , int n);
void perm_unrank (int rank , uint8_t * p , int n);

#endif
