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

#include "endpoint.h"
#include "ctype.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

static Result fail (char * err , size_t n , const char * fmt , const char * arg)
{
	if (err != NULL && n > 0) snprintf (err , n , fmt , arg);
	return RS_ERR_ARG;
}

static bool all_digits (const char * s)
{
	if (*s == '\0') return false;
	for (; *s; s++)
		if (!isdigit ((unsigned char)*s)) return false;
	return true;
}

static size_t count_char (const char * s , char c)
{
	size_t n = 0;
	for (; *s; s++) n += (*s == c);
	return n;
}

static Result set_port (Endpoint * ep , const char * port , char * err , size_t en)
{
	if (!all_digits (port) || strlen (port) > 5)
		return fail (err , en , "invalid port '%s' (use a number from 1 to 65535)" , port);
	long v = strtol (port , NULL , 10);
	if (v < 1 || v > 65535)
		return fail (err , en , "port '%s' is out of range (1-65535)" , port);
	snprintf (ep -> port , sizeof (ep -> port) , "%ld" , v);
	return RS_OK;
}

static Result set_host (Endpoint * ep , const char * host , char * err , size_t en)
{
	char tmp [ENDPOINT_HOST_MAX];
	size_t len = strlen (host);
	if (len >= 2 && host [0] == '[' && host [len - 1] == ']')
	{
		host++;
		len -= 2;
	}
	if (len >= sizeof (tmp))
		return fail (err , en , "address '%s' is too long" , host);
	memcpy (tmp , host , len);
	tmp [len] = '\0';
	for (size_t i = 0; i < len; i++)
	{
		unsigned char c = (unsigned char) tmp [i];
		if (isspace (c) || c == '/' || c == '[' || c == ']' || !isprint (c))
			return fail (err , en , "invalid address '%s'" , tmp);
	}
	ep -> wildcard = (len == 0 || strcmp (tmp , "0.0.0.0") == 0 ||
	strcmp (tmp , "::") == 0 || strcmp (tmp , "*") == 0);
	snprintf (ep -> host , sizeof (ep -> host) , "%s" , ep -> wildcard ? "" : tmp);
	return RS_OK;
}

static Result split_operand (const char * op , char * host , size_t hs ,
char * port , size_t ps , bool * has_port ,
char * err , size_t en)
{
	host [0] = port [0] = '\0';
	*has_port = false;
	if (all_digits (op))
	{
		snprintf (port , ps , "%s" , op);
		*has_port = true;
		return RS_OK;
	}
	if (op [0] == '[')
	{
		const char * close = strchr (op , ']');
		if (close == NULL) return fail (err , en , "missing ']' in '%s'" , op);
		size_t hl = (size_t)(close - op) + 1;
		if (hl >= hs) return fail (err , en , "address '%s' is too long" , op);
		memcpy (host , op , hl);
		host [hl] = '\0';
		if (close [1] == ':')
		{
			snprintf (port , ps , "%s" , close + 2);
			*has_port = true;
		}
		else if (close [1] != '\0') return fail (err , en , "unexpected text after ']' in '%s'" , op);
		return RS_OK;
	}
	size_t colons = count_char (op , ':');
	if (colons >= 2)
	{
		snprintf (host , hs , "%s" , op);
		return RS_OK;
	}
	if (colons == 1)
	{
		const char * c = strchr (op , ':');
		size_t hl = (size_t)(c - op);
		if (hl >= hs) return fail (err , en , "address '%s' is too long" , op);
		memcpy (host , op , hl);
		host [hl] = '\0';
		snprintf (port , ps , "%s" , c + 1);
		*has_port = true;
		return RS_OK;
	}
	snprintf (host , hs , "%s" , op);
	return RS_OK;
}

Result endpoint_parse (int n , const char * const * operands , Endpoint * out ,
char * err , size_t err_size)
{
	char host [ENDPOINT_HOST_MAX + 8];
	char port [ENDPOINT_PORT_MAX + 8];
	bool has_port = false;
	Result r;
	memset (out , 0 , sizeof (*out));
	host [0] = port [0] = '\0';
	if (n > 2)
		return fail (err , err_size , "too many operands after -w ('%s' ...)" , operands [2]);
	if (n == 2)
	{
		snprintf (host , sizeof (host) , "%s" , operands [0]);
		snprintf (port , sizeof (port) , "%s" , operands [1]);
		has_port = true;
	}
	else if (n == 1)
	{
		r = split_operand (operands [0] , host , sizeof (host) , port , sizeof (port) ,
		&has_port , err , err_size);
		if (r != RS_OK) return r;
	}
	r = set_host (out , host , err , err_size);
	if (r != RS_OK) return r;
	return set_port (out , has_port ? port : ENDPOINT_DEFAULT_PORT , err , err_size);
}
