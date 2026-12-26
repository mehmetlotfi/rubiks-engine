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

#include "api_internal.h"
#include "facelet.h"
#include "moves.h"
#include "solve.h"
#include "stdarg.h"
#include "stdio.h"
#include "string.h"
#include "strings.h"

void api_begin (ApiJson * j , HttpResponse * res)
{
	j -> sb = &res -> buf;
	json_writer_init (&j -> w , j -> sb);
}

void api_finish (ApiJson * j , HttpResponse * res , int status)
{
	(void) j;
	strbuf_putc (&res -> buf , '\n');
	http_response_use_buf (res , status , "application/json; charset=utf-8");
}

void api_error (HttpResponse * res , int status , const char * code , const char * message)
{
	res -> buf.len = 0;
	if (res -> buf.data != NULL) res -> buf.data [0] = '\0';
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	json_key (w , "error");
	json_begin_object (w);
	json_key (w , "code");
	json_string (w , code);
	json_key (w , "message");
	json_string (w , message);
	json_key (w , "status");
	json_int (w , status);
	json_end_object (w);
	json_end_object (w);
	api_finish (&j , res , status);
}

void api_error_fmt (HttpResponse * res , int status , const char * code , const char * fmt , ...)
{
	char msg [400];
	va_list ap;
	va_start (ap , fmt);
	vsnprintf (msg , sizeof msg , fmt , ap);
	va_end (ap);
	api_error (res , status , code , msg);
}

bool api_read_cube (const Params * p , HttpResponse * res , Cubie * out)
{
	const char * text = params_get (p , "cube");
	cubie_identity (out);
	if (text != NULL && text [0] != '\0')
	{
		char msg [200];
		FaceletError e = facelet_parse (text , out , NULL , msg , sizeof msg);
		if (e != FL_OK)
		{
			api_error (res , 422 , facelet_error_code (e) , msg);
			return false;
		}
	}
	const char * scramble = params_get (p , "scramble");
	if (scramble != NULL && scramble [0] != '\0')
	{
		Move seq [512];
		size_t n = 0;
		char msg [200];
		if (moves_parse (scramble , seq , ARRAY_LEN (seq) , &n , msg , sizeof msg) != RS_OK)
		{
			api_error (res , 400 , "invalid_moves" , msg);
			return false;
		}
		cubie_do_moves (out , seq , n);
	}
	return true;
}

bool api_read_level (const Params * p , HttpResponse * res , int default_level , int * level)
{
	const char * s = params_get (p , "level");
	*level = default_level;
	if (s == NULL || s [0] == '\0') return true;
	for (int l = LEVEL_MIN; l <= LEVEL_MAX; l++)
	{
		char num [16];
		snprintf (num , sizeof num , "%d" , l);
		if (strcmp (s , num) == 0 || strcasecmp (s , level_name (l)) == 0)
		{
			*level = l;
			return true;
		}
	}
	api_error (res , 400 , "invalid_parameter" , "level must be 1, 2, 3, 4 or fast, balanced, deep, optimal");
	return false;
}

bool api_read_count (const Params * p , HttpResponse * res , const char * key , long def , long max , long * out)
{
	*out = def;
	int r = params_int (p , key , 0 , max , out);
	if (r < 0)
	{
		api_error_fmt (res , 400 , "invalid_parameter" , "%s must be an integer from 0 to %ld" , key , max);
		return false;
	}
	return true;
}

const char * api_stage_name (int stage)
{
	switch (stage)
	{
		case STAGE_QUEUED: return "queued";
		case STAGE_PROBE: return "probe";
		case STAGE_LBL: return "layer-by-layer";
		case STAGE_TWOPHASE: return "two-phase";
		case STAGE_TABLES: return "waiting-for-tables";
		case STAGE_OPTIMAL: return "optimal-search";
		case STAGE_FINISHED: return "finished";
	}
	return "unknown";
}

void api_cube_after (const JobInfo * job , size_t n , char out [N_FACELETS + 1])
{
	Cubie c;
	facelet_parse (job -> start_cube , &c , NULL , NULL , 0);
	if (job -> has_result)
	{
		if (n > (size_t) job -> result.len) n = (size_t) job -> result.len;
		cubie_do_moves (&c , job -> result.moves , n);
	}
	facelet_from_cubie (&c , out);
}

void api_write_job (JsonWriter * w , const JobInfo * job)
{
	json_key (w , "id");
	json_string (w , job -> id);
	json_key (w , "status");
	json_string (w , job_status_name (job -> status));
	json_key (w , "level");
	json_int (w , job -> level);
	json_key (w , "level_name");
	json_string (w , level_name (job -> level));
	json_key (w , "cube");
	json_string (w , job -> start_cube);
	json_key (w , "progress");
	json_begin_object (w);
	json_key (w , "stage");
	json_string (w , api_stage_name (job -> stage));
	json_key (w , "best_length");
	if (job -> best_len >= 0) json_int (w , job -> best_len);
	else json_null (w);
	json_key (w , "lower_bound");
	json_int (w , job -> lower_bound);
	json_key (w , "nodes");
	json_int (w , (long long) job -> nodes);
	json_key (w , "elapsed_ms");
	json_number (w , job -> run_ms);
	json_end_object (w);
	if (job -> status == JOB_FAILED)
	{
		json_key (w , "error");
		json_string (w , job -> error);
	}
	if (!job -> has_result) return;
	const SolveResult * r = &job -> result;
	StrBuf text;
	strbuf_init (&text);
	moves_format (&text , r -> moves , (size_t) r -> len);
	json_key (w , "length");
	json_int (w , r -> len);
	json_key (w , "metric");
	json_string (w , "HTM");
	json_key (w , "solution");
	json_string (w , text.data != NULL ? text.data : "");
	strbuf_free (&text);
	json_key (w , "moves");
	json_begin_array (w);
	for (int i = 0; i < r -> len; i++) json_string (w , move_name (r -> moves [i]));
	json_end_array (w);
	json_key (w , "optimal");
	json_bool (w , r -> optimal);
	json_key (w , "lower_bound");
	json_int (w , r -> lower_bound);
	json_key (w , "algorithm");
	json_string (w , r -> algorithm);
	json_key (w , "timed_out");
	json_bool (w , r -> timed_out);
	json_key (w , "tables_missing");
	json_bool (w , r -> tables_missing);
	json_key (w , "solve_ms");
	json_number (w , r -> elapsed_ms);
	json_key (w , "position");
	json_int (w , (long long) job -> position);
	json_key (w , "remaining");
	json_int (w , r -> len - (long long) job -> position);
}
