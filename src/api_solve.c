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
#include "defaults.h"
#include "facelet.h"
#include "moves.h"
#include "stdio.h"
#include "string.h"

typedef struct
{
	Cubie cube;
	int level;
	double time_limit_ms;
} SolveRequest;

static bool read_request (const ApiContext * ctx , const Params * p , HttpResponse * res , SolveRequest * rq)
{
	if (!api_read_cube (p , res , &rq -> cube)) return false;
	if (!api_read_level (p , res , ctx -> default_level , &rq -> level)) return false;
	rq -> time_limit_ms = 0;
	if (params_double (p , "time_limit_ms" , 0 , 3600000.0 , &rq -> time_limit_ms) < 0)
	{
		api_error (res , 400 , "invalid_parameter" , "time_limit_ms must be a number from 0 to 3600000");
		return false;
	}
	return true;
}

static bool read_job_error (Result rc , HttpResponse * res)
{
	if (rc == RS_OK) return false;
	if (rc == RS_ERR_BUSY) api_error (res , 503 , "busy" , "the engine is busy: too many jobs, try again shortly");
	else api_error (res , 500 , "internal" , "could not start the solver");
	return true;
}

static void write_slice (JsonWriter * w , const JobInfo * job , size_t from , size_t to , bool states)
{
	const SolveResult * r = &job -> result;
	StrBuf text;
	strbuf_init (&text);
	moves_format (&text , r -> moves + from , to - from);
	json_key (w , "delivered");
	json_begin_object (w);
	json_key (w , "from");
	json_int (w , (long long) from);
	json_key (w , "to");
	json_int (w , (long long) to);
	json_key (w , "count");
	json_int (w , (long long)(to - from));
	json_key (w , "moves");
	json_begin_array (w);
	for (size_t i = from; i < to; i++) json_string (w , move_name (r -> moves [i]));
	json_end_array (w);
	json_key (w , "solution");
	json_string (w , text.data != NULL ? text.data : "");
	strbuf_free (&text);
	if (states)
	{
		json_key (w , "states");
		json_begin_array (w);
		Cubie c;
		facelet_parse (job -> start_cube , &c , NULL , NULL , 0);
		cubie_do_moves (&c , r -> moves , from);
		char buf [N_FACELETS + 1];
		for (size_t i = from; i < to; i++)
		{
			cubie_do_move (&c , r -> moves [i]);
			facelet_from_cubie (&c , buf);
			json_string (w , buf);
		}
		json_end_array (w);
	}
	char after [N_FACELETS + 1];
	api_cube_after (job , to , after);
	json_key (w , "cube_after");
	json_string (w , after);
	json_key (w , "finished");
	json_bool (w , to >= (size_t) r -> len);
	json_end_object (w);
}

void api_solve (ApiContext * ctx , const Params * p , HttpResponse * res)
{
	SolveRequest rq;
	if (!read_request (ctx , p , res , &rq)) return;
	long limit = 0;
	if (!api_read_count (p , res , "limit" , 0 , DEFAULT_DELIVERY_MAX , &limit)) return;
	bool states = false;
	params_bool (p , "include_states" , &states);
	char id [JOB_ID_LEN + 1];
	if (read_job_error (jobstore_submit (ctx -> jobs , &rq.cube , rq.level , rq.time_limit_ms , id) , res)) return;
	JobInfo job;
	jobstore_wait (ctx -> jobs , id , 0 , &job);
	if (!job.has_result)
	{
		jobstore_remove (ctx -> jobs , id);
		if (job.status == JOB_FAILED) api_error (res , 500 , "internal" , job.error);
		else api_error (res , 503 , "cancelled" , "the solve was cancelled (the server is shutting down?)");
		return;
	}
	size_t from = 0 , to = 0;
	bool found;
	size_t count = limit > 0 ? (size_t) limit : (size_t) job.result.len;
	jobstore_advance (ctx -> jobs , id , count , &job , &from , &to , &found);
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	api_write_job (w , &job);
	write_slice (w , &job , from , to , states);
	json_end_object (w);
	api_finish (&j , res , 200);
}

void api_job_create (ApiContext * ctx , const Params * p , HttpResponse * res)
{
	SolveRequest rq;
	if (!read_request (ctx , p , res , &rq)) return;
	char id [JOB_ID_LEN + 1];
	if (read_job_error (jobstore_submit (ctx -> jobs , &rq.cube , rq.level , rq.time_limit_ms , id) , res)) return;
	JobInfo job;
	jobstore_get (ctx -> jobs , id , &job);
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	api_write_job (w , &job);
	json_key (w , "links");
	json_begin_object (w);
	char url [96];
	snprintf (url , sizeof url , "/v1/jobs/%s" , id);
	json_key (w , "self");
	json_string (w , url);
	snprintf (url , sizeof url , "/v1/jobs/%s/next" , id);
	json_key (w , "next");
	json_string (w , url);
	snprintf (url , sizeof url , "/v1/jobs/%s/cancel" , id);
	json_key (w , "cancel");
	json_string (w , url);
	json_end_object (w);
	json_end_object (w);
	api_finish (&j , res , 202);
}

void api_job_list (ApiContext * ctx , const Params * p , HttpResponse * res)
{
	(void) p;
	JobInfo list [64];
	size_t n = jobstore_list (ctx -> jobs , list , ARRAY_LEN (list));
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	json_key (w , "jobs");
	json_begin_array (w);
	for (size_t i = 0; i < n; i++)
	{
		json_begin_object (w);
		json_key (w , "id");
		json_string (w , list [i].id);
		json_key (w , "status");
		json_string (w , job_status_name (list [i].status));
		json_key (w , "level");
		json_int (w , list [i].level);
		json_key (w , "length");
		if (list [i].has_result) json_int (w , list [i].result.len);
		else json_null (w);
		json_key (w , "age_ms");
		json_number (w , list [i].age_ms);
		json_end_object (w);
	}
	json_end_array (w);
	json_end_object (w);
	api_finish (&j , res , 200);
}

static void not_found (HttpResponse * res , const char * id)
{
	api_error_fmt (res , 404 , "not_found" , "no job with id '%s' (it may have expired)" , id);
}

void api_job_get (ApiContext * ctx , const char * id , const Params * p , HttpResponse * res)
{
	long wait = 0;
	if (!api_read_count (p , res , "wait_ms" , 0 , DEFAULT_LONGPOLL_MAX_MS , &wait)) return;
	JobInfo job;
	bool ok = wait > 0 ? jobstore_wait (ctx -> jobs , id , (double) wait , &job)
	: jobstore_get (ctx -> jobs , id , &job);
	if (!ok)
	{
		not_found (res , id);
		return;
	}
	ApiJson j;
	api_begin (&j , res);
	json_begin_object (&j.w);
	api_write_job (&j.w , &job);
	json_end_object (&j.w);
	api_finish (&j , res , 200);
}

void api_job_next (ApiContext * ctx , const char * id , const Params * p , HttpResponse * res)
{
	long count = 1;
	if (!api_read_count (p , res , "count" , 1 , DEFAULT_DELIVERY_MAX , &count)) return;
	bool states = false;
	params_bool (p , "include_states" , &states);
	bool all = params_get (p , "count") != NULL && count == 0;
	JobInfo job;
	size_t from = 0 , to = 0;
	bool found;
	Result rc = jobstore_advance (ctx -> jobs , id , all ? (size_t) DEFAULT_DELIVERY_MAX : (size_t) count , &job , &from , &to , &found);
	if (!found)
	{
		not_found (res , id);
		return;
	}
	if (rc == RS_ERR_STATE)
	{
		api_error_fmt (res , 409 , "not_ready" , "the job is %s: no solution to step through yet" ,
		job_status_name (job.status));
		return;
	}
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	api_write_job (w , &job);
	write_slice (w , &job , from , to , states);
	json_end_object (w);
	api_finish (&j , res , 200);
}

void api_job_seek (ApiContext * ctx , const char * id , const Params * p , HttpResponse * res)
{
	long pos = 0;
	if (params_get (p , "position") == NULL)
	{
		api_error (res , 400 , "missing_parameter" , "parameter 'position' is required");
		return;
	}
	if (!api_read_count (p , res , "position" , 0 , DEFAULT_DELIVERY_MAX , &pos)) return;
	JobInfo job;
	bool found;
	Result rc = jobstore_seek (ctx -> jobs , id , (size_t) pos , &job , &found);
	if (!found)
	{
		not_found (res , id);
		return;
	}
	if (rc == RS_ERR_STATE)
	{
		api_error (res , 409 , "not_ready" , "the job has no solution yet");
		return;
	}
	if (rc == RS_ERR_ARG)
	{
		api_error_fmt (res , 400 , "invalid_parameter" , "position must be between 0 and %d" , job.result.len);
		return;
	}
	char after [N_FACELETS + 1];
	api_cube_after (&job , job.position , after);
	ApiJson j;
	api_begin (&j , res);
	JsonWriter * w = &j.w;
	json_begin_object (w);
	json_key (w , "id");
	json_string (w , job.id);
	json_key (w , "position");
	json_int (w , (long long) job.position);
	json_key (w , "length");
	json_int (w , job.result.len);
	json_key (w , "remaining");
	json_int (w , job.result.len - (long long) job.position);
	json_key (w , "cube_after");
	json_string (w , after);
	json_end_object (w);
	api_finish (&j , res , 200);
}

void api_job_cancel (ApiContext * ctx , const char * id , HttpResponse * res)
{
	if (!jobstore_cancel (ctx -> jobs , id))
	{
		not_found (res , id);
		return;
	}
	JobInfo job;
	jobstore_get (ctx -> jobs , id , &job);
	ApiJson j;
	api_begin (&j , res);
	json_begin_object (&j.w);
	json_key (&j.w , "id");
	json_string (&j.w , id);
	json_key (&j.w , "status");
	json_string (&j.w , job_status_name (job.status));
	json_key (&j.w , "cancel_requested");
	json_bool (&j.w , true);
	json_end_object (&j.w);
	api_finish (&j , res , 200);
}

void api_job_delete (ApiContext * ctx , const char * id , HttpResponse * res)
{
	if (!jobstore_remove (ctx -> jobs , id))
	{
		not_found (res , id);
		return;
	}
	ApiJson j;
	api_begin (&j , res);
	json_begin_object (&j.w);
	json_key (&j.w , "id");
	json_string (&j.w , id);
	json_key (&j.w , "deleted");
	json_bool (&j.w , true);
	json_end_object (&j.w);
	api_finish (&j , res , 200);
}
