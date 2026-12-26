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

#ifndef RUBIKS_DEFAULTS_H
#define RUBIKS_DEFAULTS_H
#define DEFAULT_PORT              "5050"
#define DEFAULT_BIND_ADDRESS      ""
#define DEFAULT_LEVEL             2
#define DEFAULT_HTTP_THREADS      16
#define DEFAULT_HTTP_QUEUE        1024
#define DEFAULT_SOLVERS           0
#define DEFAULT_SEARCH_THREADS    0
#define DEFAULT_SEARCH_PROCESSES  0
#define DEFAULT_MAX_TIME_S        600
#define DEFAULT_MAX_JOBS          512
#define DEFAULT_JOB_QUEUE         256
#define DEFAULT_KEEP_FINISHED_MS  (15 * 60 * 1000)
#define DEFAULT_LONGPOLL_MAX_MS   30000
#define DEFAULT_DELIVERY_MAX      1000
#define DEFAULT_TABLES_AT_START   1
#define DEFAULT_L1_PROBE_DEPTH    0
#define DEFAULT_L1_PROBE_MS       0.0
#define DEFAULT_L1_TIME_MS        0.0
#define DEFAULT_L1_TARGET_LEN     0
#define DEFAULT_L1_INVERSE        false
#define DEFAULT_L2_PROBE_DEPTH    6
#define DEFAULT_L2_PROBE_MS       40.0
#define DEFAULT_L2_TIME_MS        2000.0
#define DEFAULT_L2_TARGET_LEN     0
#define DEFAULT_L2_INVERSE        false
#define DEFAULT_L3_PROBE_DEPTH    7
#define DEFAULT_L3_PROBE_MS       80.0
#define DEFAULT_L3_TIME_MS        2000.0
#define DEFAULT_L3_TARGET_LEN     0
#define DEFAULT_L3_INVERSE        false
#define DEFAULT_L4_PROBE_DEPTH    9
#define DEFAULT_L4_PROBE_MS       600.0
#define DEFAULT_L4_TIME_MS        60000.0
#define DEFAULT_L4_TARGET_LEN     18
#define DEFAULT_L4_INVERSE        true
#define DEFAULT_L2_BLEND          (1.0 / 3.0)
#define DEFAULT_L3_BLEND          (2.0 / 3.0)
#define DEFAULT_BLEND_REF_LEN     18
#define DEFAULT_BLEND_TRIES       12
#define DEFAULT_L4_TWOPHASE_SHARE  0.15
#define DEFAULT_L4_TWOPHASE_MIN_MS 300.0
#define DEFAULT_L4_TWOPHASE_MAX_MS 8000.0
#define DEFAULT_TWOPHASE_MAX_LEN  30

#endif
