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

#ifndef RUBIKS_MOVES_H
#define RUBIKS_MOVES_H

#include "common.h"
#include "strbuf.h"

const char * move_name (Move m);

Move move_inverse (Move m);

Result moves_parse (const char * text , Move * out , size_t cap , size_t * n ,
char * err , size_t err_size);

void moves_format (StrBuf * sb , const Move * m , size_t n);

void moves_invert (const Move * in , size_t n , Move * out);

#endif
