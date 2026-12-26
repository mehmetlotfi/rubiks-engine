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

#ifndef RUBIKS_JSON_H
#define RUBIKS_JSON_H

#include "common.h"
#include "strbuf.h"

#define JSON_MAX_DEPTH 16

typedef struct
{
	StrBuf * sb;
	int depth;
	bool first [JSON_MAX_DEPTH + 1];
	bool after_key;
} JsonWriter;

void json_writer_init (JsonWriter * w , StrBuf * sb);
void json_begin_object (JsonWriter * w);
void json_end_object (JsonWriter * w);
void json_begin_array (JsonWriter * w);
void json_end_array (JsonWriter * w);
void json_key (JsonWriter * w , const char * key);
void json_string (JsonWriter * w , const char * s);
void json_int (JsonWriter * w , long long v);
void json_number (JsonWriter * w , double v);
void json_bool (JsonWriter * w , bool v);
void json_null (JsonWriter * w);

typedef enum
{
	J_NULL , J_BOOL , J_NUMBER , J_STRING , J_ARRAY , J_OBJECT
} JsonType;

typedef struct JsonValue
{
	JsonType type;
	bool boolean;
	double number;
	char * string;
	size_t count;
	struct JsonValue * items;
	char ** keys;
} JsonValue;

JsonValue * json_parse (const char * text , char * err , size_t err_size);
void json_free (JsonValue * v);

const JsonValue * json_get (const JsonValue * obj , const char * key);

#endif
