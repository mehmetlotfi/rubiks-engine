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
#include "stdio.h"
#include "string.h"
#include "time.h"

void api_validate (const ApiContext * ctx , const Params * p , HttpResponse * res)
{
	(void) ctx;
	const char * text = params_get (p , "cube");
	if (text == NULL)
	{
		api_error (res , 400 , "missing_parameter" , "parameter 'cube' is required");
		return;
	}
	char msg [200] , norm [N_FACELETS + 1];
	Cubie c;
	FaceletError e = facelet_parse (text , &c , norm , msg , sizeof msg);
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	json_key (w , "valid");
	json_bool (w , e == FL_OK);
	if (e == FL_OK)
	{
		json_key (w , "cube");
		json_string (w , norm);
		json_key (w , "solved");
		json_bool (w , cubie_is_solved (&c));
	}
	else
	{
		json_key (w , "error");
		json_begin_object (w);
		json_key (w , "code");
		json_string (w , facelet_error_code (e));
		json_key (w , "message");
		json_string (w , msg);
		json_end_object (w);
	}
	json_end_object (w);
	api_finish (&j , res , 200);
}

void api_apply (const ApiContext * ctx , const Params * p , HttpResponse * res)
{
	(void) ctx;
	Cubie c;
	if (!api_read_cube (p , res , &c)) return;
	const char * text = params_get (p , "moves");
	Move seq [512];
	size_t n = 0;
	char msg [200];
	if (text != NULL && moves_parse (text , seq , ARRAY_LEN (seq) , &n , msg , sizeof msg) != RS_OK)
	{
		api_error (res , 400 , "invalid_moves" , msg);
		return;
	}
	bool states = false;
	params_bool (p , "include_states" , &states);
	char before [N_FACELETS + 1] , after [N_FACELETS + 1];
	facelet_from_cubie (&c , before);
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	json_key (w , "from");
	json_string (w , before);
	if (states)
	{
		json_key (w , "states");
		json_begin_array (w);
		Cubie t = c;
		for (size_t i = 0; i < n; i++)
		{
			cubie_do_move (&t , seq [i]);
			facelet_from_cubie (&t , after);
			json_string (w , after);
		}
		json_end_array (w);
	}
	cubie_do_moves (&c , seq , n);
	facelet_from_cubie (&c , after);
	json_key (w , "cube");
	json_string (w , after);
	json_key (w , "length");
	json_int (w , (long long) n);
	json_key (w , "solved");
	json_bool (w , cubie_is_solved (&c));
	json_end_object (w);
	api_finish (&j , res , 200);
}

void api_random (const ApiContext * ctx , const Params * p , HttpResponse * res)
{
	(void) ctx;
	long moves = 0 , seed = 0;
	if (!api_read_count (p , res , "moves" , 0 , 200 , &moves)) return;
	bool has_seed = params_get (p , "seed") != NULL;
	if (!api_read_count (p , res , "seed" , 0 , 2147483647L , &seed)) return;
	uint64_t rng;
	if (has_seed) rng = (uint64_t) seed * 2654435761ULL + 1;
	else
	{
		struct timespec ts;
		clock_gettime (CLOCK_REALTIME , &ts);
		rng = (uint64_t) ts.tv_nsec * 1000003ULL ^ (uint64_t) ts.tv_sec;
	}
	Cubie c;
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	if (moves > 0)
	{
		cubie_identity (&c);
		StrBuf text;
		strbuf_init (&text);
		int last = -1;
		for (long i = 0; i < moves; i++)
		{
			Move m;
			do
			{
				m = (Move)(rng_next (&rng) % N_MOVES);
			} while (MOVE_FACE (m) == last);
			last = MOVE_FACE (m);
			cubie_do_move (&c , m);
			if (i > 0) strbuf_putc (&text , ' ');
			strbuf_puts (&text , move_name (m));
		}
		json_key (w , "kind");
		json_string (w , "scramble");
		json_key (w , "scramble");
		json_string (w , text.data != NULL ? text.data : "");
		strbuf_free (&text);
	}
	else
	{
		cubie_random (&c , &rng);
		json_key (w , "kind");
		json_string (w , "random-state");
	}
	char out [N_FACELETS + 1];
	facelet_from_cubie (&c , out);
	json_key (w , "cube");
	json_string (w , out);
	json_end_object (w);
	api_finish (&j , res , 200);
}
