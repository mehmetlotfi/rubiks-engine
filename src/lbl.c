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

#include "lbl.h"
#include "facelet.h"
#include "stdio.h"
#include "string.h"

typedef int LblColor;

typedef enum
{
	LF_U = 0 , LF_D = 1 , LF_F = 2 , LF_B = 3 , LF_L = 4 , LF_R = 5
} LblFace;

typedef enum
{
	LM_U = 0 , LM_U_PRIME = 1 , LM_U2 = 2 ,
	LM_D = 3 , LM_D_PRIME = 4 , LM_D2 = 5 ,
	LM_F = 6 , LM_F_PRIME = 7 , LM_F2 = 8 ,
	LM_B = 9 , LM_B_PRIME = 10 , LM_B2 = 11 ,
	LM_L = 12 , LM_L_PRIME = 13 , LM_L2 = 14 ,
	LM_R = 15 , LM_R_PRIME = 16 , LM_R2 = 17
} LblMove;

enum
{
	LV_CW = 0 , LV_CCW = 1 , LV_HALF = 2
};
#define LM_FACE(m)       ((LblFace)((m) / 3))
#define LM_VARIANT(m)    ((m) % 3)
#define LM_MAKE(f, v)    ((LblMove)(((f) * 3) + (v)))

typedef struct
{
	LblColor stickers [6] [9];
} LblCube;

typedef struct
{
	LblMove moves [LBL_MAX_MOVES];
	size_t move_count;
	int phase_start [LBL_PHASES + 1];
	const atomic_bool *cancel;
} LblWork;

static LblColor lbl_center (const LblCube * c , LblFace f)
{
	return c -> stickers [f] [4];
}

static bool lbl_cube_solved (const LblCube * c)
{
	for (int f = 0; f < 6; f++)
		for (int i = 0; i < 9; i++)
			if (c -> stickers [f] [i] != c -> stickers [f] [4]) return false;
	return true;
}

typedef struct
{
	LblFace face;
	int idx;
} LblPos;

static void face_rotate_cw (LblColor face [9])
{
	LblColor tmp [9];
	tmp [0] = face [6];
	tmp [1] = face [3];
	tmp [2] = face [0];
	tmp [3] = face [7];
	tmp [4] = face [4];
	tmp [5] = face [1];
	tmp [6] = face [8];
	tmp [7] = face [5];
	tmp [8] = face [2];
	memcpy (face , tmp , sizeof (tmp));
}

typedef struct
{
	LblFace face;
	int pos;
} LblRef;

static void ring_rotate_cw (LblCube * c , const LblRef ring [12])
{
	LblColor saved [12];
	for (int i = 0; i < 12; i++)
	{
		saved [i] = c -> stickers [ring [i].face] [ring [i].pos];
	}
	for (int i = 0; i < 12; i++)
	{
		int dst = (i + 3) % 12;
		c -> stickers [ring [dst].face] [ring [dst].pos] = saved [i];
	}
}

static const LblRef RING_U [12] = {
	{ LF_B , 2 } , { LF_B , 1 } , { LF_B , 0 } ,
	{ LF_R , 2 } , { LF_R , 1 } , { LF_R , 0 } ,
	{ LF_F , 2 } , { LF_F , 1 } , { LF_F , 0 } ,
	{ LF_L , 2 } , { LF_L , 1 } , { LF_L , 0 } ,
};

static const LblRef RING_D [12] = {
	{ LF_F , 6 } , { LF_F , 7 } , { LF_F , 8 } ,
	{ LF_R , 6 } , { LF_R , 7 } , { LF_R , 8 } ,
	{ LF_B , 6 } , { LF_B , 7 } , { LF_B , 8 } ,
	{ LF_L , 6 } , { LF_L , 7 } , { LF_L , 8 } ,
};

static const LblRef RING_F [12] = {
	{ LF_U , 6 } , { LF_U , 7 } , { LF_U , 8 } ,
	{ LF_R , 0 } , { LF_R , 3 } , { LF_R , 6 } ,
	{ LF_D , 2 } , { LF_D , 1 } , { LF_D , 0 } ,
	{ LF_L , 8 } , { LF_L , 5 } , { LF_L , 2 } ,
};

static const LblRef RING_B [12] = {
	{ LF_U , 2 } , { LF_U , 1 } , { LF_U , 0 } ,
	{ LF_L , 0 } , { LF_L , 3 } , { LF_L , 6 } ,
	{ LF_D , 6 } , { LF_D , 7 } , { LF_D , 8 } ,
	{ LF_R , 8 } , { LF_R , 5 } , { LF_R , 2 } ,
};

static const LblRef RING_L [12] = {
	{ LF_U , 0 } , { LF_U , 3 } , { LF_U , 6 } ,
	{ LF_F , 0 } , { LF_F , 3 } , { LF_F , 6 } ,
	{ LF_D , 0 } , { LF_D , 3 } , { LF_D , 6 } ,
	{ LF_B , 8 } , { LF_B , 5 } , { LF_B , 2 } ,
};

static const LblRef RING_R [12] = {
	{ LF_U , 8 } , { LF_U , 5 } , { LF_U , 2 } ,
	{ LF_B , 0 } , { LF_B , 3 } , { LF_B , 6 } ,
	{ LF_D , 8 } , { LF_D , 5 } , { LF_D , 2 } ,
	{ LF_F , 8 } , { LF_F , 5 } , { LF_F , 2 } ,
};

static void apply_face_cw (LblCube * c , LblFace f)
{
	const LblRef * ring = NULL;
	switch (f)
	{
		case LF_U: ring = RING_U;
			break;
		case LF_D: ring = RING_D;
			break;
		case LF_F: ring = RING_F;
			break;
		case LF_B: ring = RING_B;
			break;
		case LF_L: ring = RING_L;
			break;
		case LF_R: ring = RING_R;
			break;
		default: return;
	}
	face_rotate_cw (c -> stickers [f]);
	ring_rotate_cw (c , ring);
}

static void lbl_cube_apply (LblCube * c , LblMove m)
{
	LblFace f = LM_FACE (m);
	int v = LM_VARIANT (m);
	int turns = (v == LV_CW) ? 1 : (v == LV_CCW) ? 3 : 2;
	for (int i = 0; i < turns; i++) apply_face_cw (c , f);
}

const LblPos LBL_CORNER_SLOTS [8] [3] = {
	{ {LF_U , 8} , {LF_R , 0} , {LF_F , 2} } ,
	{ {LF_U , 6} , {LF_F , 0} , {LF_L , 2} } ,
	{ {LF_U , 0} , {LF_L , 0} , {LF_B , 2} } ,
	{ {LF_U , 2} , {LF_B , 0} , {LF_R , 2} } ,
	{ {LF_D , 2} , {LF_F , 8} , {LF_R , 6} } ,
	{ {LF_D , 0} , {LF_L , 8} , {LF_F , 6} } ,
	{ {LF_D , 6} , {LF_B , 8} , {LF_L , 6} } ,
	{ {LF_D , 8} , {LF_R , 8} , {LF_B , 6} } ,
};

const LblPos LBL_EDGE_SLOTS [12] [2] = {
	{ {LF_U , 1} , {LF_B , 1} } ,
	{ {LF_U , 3} , {LF_L , 1} } ,
	{ {LF_U , 5} , {LF_R , 1} } ,
	{ {LF_U , 7} , {LF_F , 1} } ,
	{ {LF_D , 7} , {LF_B , 7} } ,
	{ {LF_D , 3} , {LF_L , 7} } ,
	{ {LF_D , 5} , {LF_R , 7} } ,
	{ {LF_D , 1} , {LF_F , 7} } ,
	{ {LF_F , 3} , {LF_L , 5} } ,
	{ {LF_F , 5} , {LF_R , 3} } ,
	{ {LF_B , 3} , {LF_R , 5} } ,
	{ {LF_B , 5} , {LF_L , 3} } ,
};

static void sol_push (LblWork * s , LblMove m)
{
	if (s -> move_count < LBL_MAX_MOVES) s -> moves [s -> move_count++] = m;
}

static void begin_phase (LblWork * s , int p)
{
	s -> phase_start [p] = (int) s -> move_count;
}

static void simplify_from (LblWork * s , size_t start)
{
	size_t w = start;
	for (size_t r = start; r < s -> move_count; r++)
	{
		LblMove m = s -> moves [r];
		if (w > start && LM_FACE (s -> moves [w - 1]) == LM_FACE (m))
		{
			static const int q [3] = { 1 , 3 , 2 };
			int total = (q [LM_VARIANT (s -> moves [w - 1])] + q [LM_VARIANT (m)]) % 4;
			w--;
			if (total == 1) s -> moves [w++] = LM_MAKE (LM_FACE (m) , LV_CW);
			else if (total == 2) s -> moves [w++] = LM_MAKE (LM_FACE (m) , LV_HALF);
			else if (total == 3) s -> moves [w++] = LM_MAKE (LM_FACE (m) , LV_CCW);
		}
		else
		{
			s -> moves [w++] = m;
		}
	}
	s -> move_count = w;
}

static LblColor st (const LblCube * c , LblPos p)
{
	return c -> stickers [p.face] [p.idx];
}

static bool edge_exact (const LblCube * c , int s)
{
	return st (c , LBL_EDGE_SLOTS [s] [0]) == lbl_center (c , LBL_EDGE_SLOTS [s] [0].face) &&
	st (c , LBL_EDGE_SLOTS [s] [1]) == lbl_center (c , LBL_EDGE_SLOTS [s] [1].face);
}

static bool corner_exact (const LblCube * c , int s)
{
	for (int k = 0; k < 3; k++)
		if (st (c , LBL_CORNER_SLOTS [s] [k]) != lbl_center (c , LBL_CORNER_SLOTS [s] [k].face))
			return false;
	return true;
}

static bool corner_placed (const LblCube * c , int s)
{
	unsigned have = 0 , want = 0;
	for (int k = 0; k < 3; k++)
	{
		have |= 1u << (int) st (c , LBL_CORNER_SLOTS [s] [k]);
		want |= 1u << (int) lbl_center (c , LBL_CORNER_SLOTS [s] [k].face);
	}
	return have == want;
}

enum
{
	E_UB , E_UL , E_UR , E_UF , E_DB , E_DL , E_DR , E_DF , E_FL , E_FR , E_BR , E_BL
};
enum
{
	C_URF , C_UFL , C_ULB , C_UBR , C_DFR , C_DLF , C_DBL , C_DRB
};

#define MASK_CROSS   ((1u << E_DB) | (1u << E_DL) | (1u << E_DR) | (1u << E_DF))
#define MASK_MIDDLE  ((1u << E_FL) | (1u << E_FR) | (1u << E_BR) | (1u << E_BL))
#define MASK_UEDGES  ((1u << E_UB) | (1u << E_UL) | (1u << E_UR) | (1u << E_UF))
#define MASK_DCORN   ((1u << C_DFR) | (1u << C_DLF) | (1u << C_DBL) | (1u << C_DRB))
#define MASK_UCORN   ((1u << C_URF) | (1u << C_UFL) | (1u << C_ULB) | (1u << C_UBR))

typedef struct
{
	unsigned e_need , c_need;
	unsigned e_cand , c_cand;
	bool want_new;
	bool ucross;
	bool ucorner_placed;
} Goal;

static bool goal_ok (const LblCube * c , const Goal * g)
{
	for (int s = 0; s < 12; s++)
		if ((g -> e_need >> s) & 1u) if (!edge_exact (c , s)) return false;
	for (int s = 0; s < 8; s++)
		if ((g -> c_need >> s) & 1u) if (!corner_exact (c , s)) return false;
	if (g -> ucross)
	{
		LblColor top = lbl_center (c , LF_U);
		if (c -> stickers [LF_U] [1] != top || c -> stickers [LF_U] [3] != top ||
		c -> stickers [LF_U] [5] != top || c -> stickers [LF_U] [7] != top)
			return false;
	}
	if (g -> ucorner_placed)
	{
		for (int s = C_URF; s <= C_UBR; s++) if (!corner_placed (c , s)) return false;
	}
	if (g -> want_new)
	{
		for (int s = 0; s < 12; s++)
			if (((g -> e_cand >> s) & 1u) && ! ((g -> e_need >> s) & 1u) && edge_exact (c , s)) return true;
		for (int s = 0; s < 8; s++)
			if (((g -> c_cand >> s) & 1u) && ! ((g -> c_need >> s) & 1u) && corner_exact (c , s)) return true;
		return false;
	}
	return true;
}

static unsigned edges_solved (const LblCube * c , unsigned domain)
{
	unsigned m = 0;
	for (int s = 0; s < 12; s++) if (((domain >> s) & 1u) && edge_exact (c , s)) m |= 1u << s;
	return m;
}
static unsigned corners_solved (const LblCube * c , unsigned domain)
{
	unsigned m = 0;
	for (int s = 0; s < 8; s++) if (((domain >> s) & 1u) && corner_exact (c , s)) m |= 1u << s;
	return m;
}

#define MACRO_MAX_MOVES 48
#define MAX_MACROS      40

typedef struct
{
	LblMove mv [MACRO_MAX_MOVES];
	int n;
	int family;
} Macro;

static LblFace rot_y (LblFace f)
{
	switch (f)
	{
		case LF_F: return LF_R;
		case LF_R: return LF_B;
		case LF_B: return LF_L;
		case LF_L: return LF_F;
		default: return f;
	}
}

static bool macro_make (Macro * m , const char * alg , int yrot , int power , int family)
{
	LblMove base [16];
	int nb = 0;
	for (const char * p = alg; *p != '\0';)
	{
		while (*p == ' ') p++;
		if (*p == '\0') break;
		LblFace f;
		switch (*p)
		{
			case 'U': f = LF_U;
				break;
			case 'D': f = LF_D;
				break;
			case 'F': f = LF_F;
				break;
			case 'B': f = LF_B;
				break;
			case 'L': f = LF_L;
				break;
			case 'R': f = LF_R;
				break;
			default: return false;
		}
		p++;
		int v = LV_CW;
		if (*p == '\'')
		{
			v = LV_CCW;
			p++;
		}
		else if (*p == '2')
		{
			v = LV_HALF;
			p++;
		}
		if ((*p != '\0' && *p != ' ') || nb >= 16) return false;
		for (int i = 0; i < yrot; i++) f = rot_y (f);
		base [nb++] = LM_MAKE (f , v);
	}
	m -> n = 0;
	m -> family = family;
	for (int p = 0; p < power; p++)
		for (int i = 0; i < nb; i++)
		{
			if (m -> n >= MACRO_MAX_MOVES) return false;
			m -> mv [m -> n++] = base [i];
		}
	return true;
}

static void macro_apply (LblCube * c , const Macro * m)
{
	for (int i = 0; i < m -> n; i++) lbl_cube_apply (c , m -> mv [i]);
}

#define MAX_SEARCH_DEPTH 8
#define NODE_BUDGET      60000000L

typedef struct
{
	const Macro * macros;
	int nmacros;
	const Goal * goal;
	bool minimize;
	bool opp_prune;
	const atomic_bool *cancel;
	long nodes;
	int cur [MAX_SEARCH_DEPTH];
	int best [MAX_SEARCH_DEPTH];
	int best_len;
	int best_moves;
} Search;

static bool opposite_pair (int a , int b)
{
	return (a == LF_U && b == LF_D) || (a == LF_D && b == LF_U) ||
	(a == LF_F && b == LF_B) || (a == LF_B && b == LF_F) ||
	(a == LF_L && b == LF_R) || (a == LF_R && b == LF_L);
}

static void search_dfs (Search * s , const LblCube * state , int depth , int limit ,
int prev_family , int moves_so_far)
{
	if (s -> nodes++ > NODE_BUDGET) return;
	if ((s -> nodes & 0x3FFF) == 0 && s -> cancel != NULL && atomic_load (s -> cancel))
	{
		s -> nodes = NODE_BUDGET + 1;
		return;
	}
	if (goal_ok (state , s -> goal))
	{
		if (moves_so_far < s -> best_moves)
		{
			s -> best_moves = moves_so_far;
			s -> best_len = depth;
			memcpy (s -> best , s -> cur , sizeof (int) * (size_t) depth);
		}
		return;
	}
	if (depth >= limit) return;
	for (int i = 0; i < s -> nmacros; i++)
	{
		const Macro * m = &s -> macros [i];
		if (m -> family >= 0 && m -> family == prev_family) continue;
		if (s -> opp_prune && prev_family >= 0 && m -> family >= 0 &&
		opposite_pair (prev_family , m -> family) && prev_family > m -> family)
			continue;
		LblCube next = *state;
		macro_apply (&next , m);
		s -> cur [depth] = i;
		search_dfs (s , &next , depth + 1 , limit , m -> family , moves_so_far + m -> n);
		if (!s -> minimize && s -> best_len >= 0) return;
		if (s -> nodes > NODE_BUDGET) return;
	}
}

static bool run_search (LblCube * start , const Goal * goal , const Macro * macros , int n ,
int max_depth , bool minimize , bool opp_prune , LblWork * out)
{
	Search s;
	memset (&s , 0 , sizeof (s));
	s.macros = macros;
	s.nmacros = n;
	s.goal = goal;
	s.minimize = minimize;
	s.opp_prune = opp_prune;
	s.cancel = out -> cancel;
	for (int limit = 0; limit <= max_depth && limit < MAX_SEARCH_DEPTH; limit++)
	{
		s.best_len = -1;
		s.best_moves = 1 << 30;
		s.minimize = minimize && limit <= 4;
		search_dfs (&s , start , 0 , limit , -1 , 0);
		if (s.best_len >= 0)
		{
			for (int i = 0; i < s.best_len; i++)
			{
				const Macro * m = &macros [s.best [i]];
				for (int k = 0; k < m -> n; k++) sol_push (out , m -> mv [k]);
				macro_apply (start , m);
			}
			return true;
		}
		if (s.nodes > NODE_BUDGET) return false;
	}
	return false;
}

static int add_u_turns (Macro * list , int n)
{
	macro_make (&list [n++] , "U" , 0 , 1 , 100);
	macro_make (&list [n++] , "U'" , 0 , 1 , 100);
	macro_make (&list [n++] , "U2" , 0 , 1 , 100);
	return n;
}

static int add_alg (Macro * list , int n , const char * alg , int max_power , bool full_cycle)
{
	for (int y = 0; y < 4; y++)
		for (int p = 1; p <= max_power; p++)
			macro_make (&list [n++] , alg , y , p , full_cycle ? 200 + y : -1);
	return n;
}

static bool solve_white_cross (LblCube * c , LblWork * out)
{
	static const LblFace faces [5] = { LF_U , LF_F , LF_R , LF_B , LF_L };
	Macro list [MAX_MACROS];
	int n = 0;
	for (int fi = 0; fi < 5; fi++)
		for (int v = 0; v < 3; v++)
		{
			list [n].n = 1;
			list [n].mv [0] = LM_MAKE (faces [fi] , v);
			list [n].family = faces [fi];
			n++;
		}
	for (int round = 0; round < 4; round++)
	{
		Goal g;
		memset (&g , 0 , sizeof (g));
		g.e_need = edges_solved (c , MASK_CROSS);
		g.e_cand = MASK_CROSS;
		g.want_new = true;
		if (g.e_need == MASK_CROSS) return true;
		if (!run_search (c , &g , list , n , 8 , false , true , out)) return false;
	}
	return edges_solved (c , MASK_CROSS) == MASK_CROSS;
}

static bool solve_white_corners (LblCube * c , LblWork * out)
{
	Macro list [MAX_MACROS];
	int n = add_u_turns (list , 0);
	n = add_alg (list , n , "R' D' R D" , 5 , true);
	for (int round = 0; round < 4; round++)
	{
		Goal g;
		memset (&g , 0 , sizeof (g));
		g.e_need = MASK_CROSS;
		g.c_need = corners_solved (c , MASK_DCORN);
		g.c_cand = MASK_DCORN;
		g.want_new = true;
		if (g.c_need == MASK_DCORN) return true;
		if (!run_search (c , &g , list , n , 5 , true , false , out)) return false;
	}
	return corners_solved (c , MASK_DCORN) == MASK_DCORN;
}

static bool solve_middle_edges (LblCube * c , LblWork * out)
{
	Macro list [MAX_MACROS];
	int n = add_u_turns (list , 0);
	n = add_alg (list , n , "U R U' R' U' F' U F" , 1 , false);
	n = add_alg (list , n , "U' L' U L U F U' F'" , 1 , false);
	for (int round = 0; round < 4; round++)
	{
		Goal g;
		memset (&g , 0 , sizeof (g));
		g.e_need = MASK_CROSS | edges_solved (c , MASK_MIDDLE);
		g.c_need = MASK_DCORN;
		g.e_cand = MASK_MIDDLE;
		g.want_new = true;
		if ((g.e_need & MASK_MIDDLE) == MASK_MIDDLE) return true;
		if (!run_search (c , &g , list , n , 6 , true , false , out)) return false;
	}
	return edges_solved (c , MASK_MIDDLE) == MASK_MIDDLE;
}

static bool solve_yellow_cross (LblCube * c , LblWork * out)
{
	Macro list [MAX_MACROS];
	int n = add_u_turns (list , 0);
	n = add_alg (list , n , "F R U R' U' F'" , 1 , false);
	Goal g;
	memset (&g , 0 , sizeof (g));
	g.e_need = MASK_CROSS | MASK_MIDDLE;
	g.c_need = MASK_DCORN;
	g.ucross = true;
	return run_search (c , &g , list , n , 7 , true , false , out);
}

static bool solve_yellow_edges (LblCube * c , LblWork * out)
{
	Macro list [MAX_MACROS];
	int n = add_u_turns (list , 0);
	n = add_alg (list , n , "R U R' U R U2 R' U" , 1 , false);
	Goal g;
	memset (&g , 0 , sizeof (g));
	g.e_need = MASK_CROSS | MASK_MIDDLE | MASK_UEDGES;
	g.c_need = MASK_DCORN;
	return run_search (c , &g , list , n , 7 , true , false , out);
}

static bool solve_yellow_corner_pos (LblCube * c , LblWork * out)
{
	Macro list [MAX_MACROS];
	int n = add_u_turns (list , 0);
	n = add_alg (list , n , "U R U' L' U R' U' L" , 2 , true);
	Goal g;
	memset (&g , 0 , sizeof (g));
	g.e_need = MASK_CROSS | MASK_MIDDLE | MASK_UEDGES;
	g.c_need = MASK_DCORN;
	g.ucorner_placed = true;
	return run_search (c , &g , list , n , 7 , true , false , out);
}

static bool solve_yellow_corner_ori (LblCube * c , LblWork * out)
{
	static const LblMove ALG [4] = { LM_R_PRIME , LM_D_PRIME , LM_R , LM_D };
	for (int corner = 0; corner < 4; corner++)
	{
		int guard = 0;
		while (c -> stickers [LF_U] [8] != lbl_center (c , LF_U))
		{
			for (int i = 0; i < 4; i++)
			{
				lbl_cube_apply (c , ALG [i]);
				sol_push (out , ALG [i]);
			}
			if (++guard > 6) return false;
		}
		if (corner < 3)
		{
			lbl_cube_apply (c , LM_U);
			sol_push (out , LM_U);
		}
	}
	for (int k = 0; k < 4 && !lbl_cube_solved (c); k++)
	{
		lbl_cube_apply (c , LM_U);
		sol_push (out , LM_U);
	}
	return lbl_cube_solved (c);
}

static const LblFace ENGINE_TO_LBL [6] = { LF_U , LF_R , LF_F , LF_D , LF_L , LF_B };
static const int LBL_TO_ENGINE [6] = { 0 , 3 , 2 , 5 , 4 , 1 };

static bool cube_from_cubie (const Cubie * cubie , LblCube * out)
{
	char s [N_FACELETS + 1];
	facelet_from_cubie (cubie , s);
	static const char L [] = "URFDLB";
	for (int f = 0; f < 6; f++)
		for (int i = 0; i < 9; i++)
		{
			const char * p = strchr (L , s [f * 9 + i]);
			if (p == NULL || *p == '\0') return false;
			out -> stickers [ENGINE_TO_LBL [f]] [i] = (LblColor)(p - L);
		}
	return true;
}

static Move move_to_engine (LblMove m)
{
	int power = LM_VARIANT (m) == LV_CW ? 1 : LM_VARIANT (m) == LV_HALF ? 2 : 3;
	return MAKE_MOVE (LBL_TO_ENGINE [LM_FACE (m)] , power);
}

typedef bool (*PhaseFn)(LblCube * , LblWork *);

Result lbl_solve (const Cubie * cube , const atomic_bool *cancel , LblSolution * out)
{
	if (cube == NULL || out == NULL) return RS_ERR_ARG;
	memset (out , 0 , sizeof *out);
	if (cubie_verify (cube) != CUBIE_OK) return RS_ERR_ARG;
	LblCube c;
	if (!cube_from_cubie (cube , &c)) return RS_ERR_INTERNAL;
	static const PhaseFn fn [LBL_PHASES] = {
		solve_white_cross , solve_white_corners , solve_middle_edges ,
		solve_yellow_cross , solve_yellow_edges , solve_yellow_corner_pos ,
		solve_yellow_corner_ori ,
	};
	LblWork work;
	memset (&work , 0 , sizeof work);
	work.cancel = cancel;
	for (int p = 0; p < LBL_PHASES; p++)
	{
		begin_phase (&work , p);
		size_t start = work.move_count;
		if (!fn [p] (&c , &work))
		{
			if (cancel != NULL && atomic_load (cancel)) return RS_ERR_CANCELLED;
			return RS_ERR_STATE;
		}
		simplify_from (&work , start);
	}
	work.phase_start [LBL_PHASES] = (int) work.move_count;
	Cubie check = *cube;
	for (size_t i = 0; i < work.move_count; i++) cubie_do_move (&check , move_to_engine (work.moves [i]));
	if (!cubie_is_solved (&check)) return RS_ERR_STATE;
	out -> len = (int) work.move_count;
	for (size_t i = 0; i < work.move_count; i++) out -> moves [i] = move_to_engine (work.moves [i]);
	memcpy (out -> phase_start , work.phase_start , sizeof out -> phase_start);
	return RS_OK;
}
