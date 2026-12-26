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

#include "params.h"
#include "json.h"
#include "ctype.h"
#include "errno.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

void url_decode (char * s)
{
	char * out = s;
	for (const char * in = s; *in; in++)
	{
		if (*in == '+') *out++ = ' ';
		else if (*in == '%' && isxdigit ((unsigned char) in [1]) && isxdigit ((unsigned char) in [2]))
		{
			char hex [3] = { in [1] , in [2] , 0 };
			*out++ = (char) strtol (hex , NULL , 16);
			in += 2;
		}
		else *out++ = *in;
	}
	*out = '\0';
}

static void set_param (Params * p , const char * key , const char * val)
{
	for (int i = 0; i < p -> count; i++)
		if (strcmp (p -> key [i] , key) == 0)
		{
			snprintf (p -> val [i] , PARAM_VAL_MAX , "%s" , val);
			return;
		}
	if (p -> count >= PARAMS_MAX) return;
	snprintf (p -> key [p -> count] , PARAM_KEY_MAX , "%s" , key);
	snprintf (p -> val [p -> count] , PARAM_VAL_MAX , "%s" , val);
	p -> count++;
}

static void parse_query (Params * p , const char * query)
{
	char buf [HTTP_MAX_QUERY];
	snprintf (buf , sizeof buf , "%s" , query);
	char * save = NULL;
	for (char * pair = strtok_r (buf , "&" , &save); pair != NULL; pair = strtok_r (NULL , "&" , &save))
	{
		char * eq = strchr (pair , '=');
		if (eq != NULL) *eq++ = '\0';
		url_decode (pair);
		if (eq != NULL) url_decode (eq);
		if (pair [0] != '\0') set_param (p , pair , eq != NULL ? eq : "true");
	}
}

static bool parse_body (Params * p , const char * body , char * err , size_t err_size)
{
	JsonValue * root = json_parse (body , err , err_size);
	if (root == NULL) return false;
	if (root -> type != J_OBJECT)
	{
		snprintf (err , err_size , "the JSON body must be an object like {\"level\":3}");
		json_free (root);
		return false;
	}
	for (size_t i = 0; i < root -> count; i++)
	{
		const JsonValue * v = &root -> items [i];
		char text [PARAM_VAL_MAX];
		switch (v -> type)
		{
			case J_STRING: snprintf (text , sizeof text , "%s" , v -> string);
				break;
			case J_NUMBER:
				if (v -> number == (double)(long long) v -> number) snprintf (text , sizeof text , "%lld" , (long long) v -> number);
				else snprintf (text , sizeof text , "%g" , v -> number);
				break;
			case J_BOOL: snprintf (text , sizeof text , "%s" , v -> boolean ? "true" : "false");
				break;
			case J_ARRAY:
				{
					text [0] = '\0';
					for (size_t k = 0; k < v -> count; k++)
					{
						if (v -> items [k].type != J_STRING) continue;
						size_t used = strlen (text);
						snprintf (text + used , sizeof text - used , "%s%s" , used ? " " : "" , v -> items [k].string);
					}
					break;
				}
			default: continue;
		}
		set_param (p , root -> keys [i] , text);
	}
	json_free (root);
	return true;
}

bool params_from_request (Params * p , const HttpRequest * req , char * err , size_t err_size)
{
	memset (p , 0 , sizeof (*p));
	if (req -> query [0] != '\0') parse_query (p , req -> query);
	const char * b = req -> body;
	while (*b == ' ' || *b == '\n' || *b == '\r' || *b == '\t') b++;
	if (*b != '\0')
	{
		if (!parse_body (p , b , err , err_size)) return false;
	}
	return true;
}

const char * params_get (const Params * p , const char * key)
{
	for (int i = 0; i < p -> count; i++)
		if (strcmp (p -> key [i] , key) == 0) return p -> val [i];
	return NULL;
}

int params_int (const Params * p , const char * key , long min , long max , long * out)
{
	const char * s = params_get (p , key);
	if (s == NULL) return 0;
	char * end = NULL;
	errno = 0;
	long v = strtol (s , &end , 10);
	if (end == s || *end != '\0' || errno != 0 || v < min || v > max) return -1;
	*out = v;
	return 1;
}

int params_double (const Params * p , const char * key , double min , double max , double * out)
{
	const char * s = params_get (p , key);
	if (s == NULL) return 0;
	char * end = NULL;
	errno = 0;
	double v = strtod (s , &end);
	if (end == s || *end != '\0' || errno != 0 || v < min || v > max) return -1;
	*out = v;
	return 1;
}

int params_bool (const Params * p , const char * key , bool * out)
{
	const char * s = params_get (p , key);
	if (s == NULL) return 0;
	if (!strcmp (s , "true") || !strcmp (s , "1") || !strcmp (s , "yes") || !strcmp (s , "on"))
	{
		*out = true;
		return 1;
	}
	if (!strcmp (s , "false") || !strcmp (s , "0") || !strcmp (s , "no") || !strcmp (s , "off"))
	{
		*out = false;
		return 1;
	}
	return -1;
}
