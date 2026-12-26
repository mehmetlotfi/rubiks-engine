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

#ifndef RUBIKS_API_INTERNAL_H
#define RUBIKS_API_INTERNAL_H

#include "api.h"
#include "cubie.h"
#include "json.h"
#include "params.h"

void api_error (HttpResponse * res , int status , const char * code , const char * message);
void api_error_fmt (HttpResponse * res , int status , const char * code , const char * fmt , ...)
#if defined(__GNUC__)
__attribute__ ((format (printf , 4 , 5)))
#endif
;

typedef struct
{
	StrBuf * sb;
	JsonWriter w;
} ApiJson;
void api_begin (ApiJson * j , HttpResponse * res);
void api_finish (ApiJson * j , HttpResponse * res , int status);

bool api_read_cube (const Params * p , HttpResponse * res , Cubie * out);

bool api_read_level (const Params * p , HttpResponse * res , int default_level , int * level);

bool api_read_count (const Params * p , HttpResponse * res , const char * key , long def , long max , long * out);

const char * api_stage_name (int stage);

void api_write_job (JsonWriter * w , const JobInfo * job);

void api_cube_after (const JobInfo * job , size_t n , char out [N_FACELETS + 1]);

void api_index (const ApiContext * ctx , HttpResponse * res);
void api_home (HttpResponse * res);
void api_health (const ApiContext * ctx , HttpResponse * res);
void api_info (const ApiContext * ctx , HttpResponse * res);
void api_status (const ApiContext * ctx , HttpResponse * res);

void api_validate (const ApiContext * ctx , const Params * p , HttpResponse * res);
void api_apply (const ApiContext * ctx , const Params * p , HttpResponse * res);
void api_random (const ApiContext * ctx , const Params * p , HttpResponse * res);

void api_solve (ApiContext * ctx , const Params * p , HttpResponse * res);
void api_job_create (ApiContext * ctx , const Params * p , HttpResponse * res);
void api_job_list (ApiContext * ctx , const Params * p , HttpResponse * res);
void api_job_get (ApiContext * ctx , const char * id , const Params * p , HttpResponse * res);
void api_job_next (ApiContext * ctx , const char * id , const Params * p , HttpResponse * res);
void api_job_seek (ApiContext * ctx , const char * id , const Params * p , HttpResponse * res);
void api_job_cancel (ApiContext * ctx , const char * id , HttpResponse * res);
void api_job_delete (ApiContext * ctx , const char * id , HttpResponse * res);

#endif
