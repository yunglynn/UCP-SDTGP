// Canonical benchmark dimensions, compile-time feature switches and fixed experimental
// defaults. Publication cleanup only; executable semantics are checked against the
// frozen source.

#ifndef SEARCH_EXACT_EVALUATION_BUDGET
#define SEARCH_EXACT_EVALUATION_BUDGET 400
#endif
#if SEARCH_EXACT_EVALUATION_BUDGET > 400
#error Selected_SLPSO_search_ceiling_is_400
#endif
#if defined(MAXGEN) && MAXGEN > 50
#error Selected_SLPSO_generation_ceiling_is_50
#endif
#if defined(FIXED_GENERATION_BUDGET) && FIXED_GENERATION_BUDGET
#error Selected_SLPSO_requires_both_search_and_generation_limits
#endif
#ifndef SEARCH_EXACT_EVALUATION_BUDGET
#define SEARCH_EXACT_EVALUATION_BUDGET 400
#endif
#if SEARCH_EXACT_EVALUATION_BUDGET > 400
#error Selected_SLPSO_search_cap_is_400
#endif
#if defined(MAXGEN) && MAXGEN > 50
#error Selected_SLPSO_generation_cap_is_50
#endif
#if defined(FIXED_GENERATION_BUDGET) && FIXED_GENERATION_BUDGET
#error Selected_SLPSO_requires_both_stopping_limits
#endif
#ifndef CED_SCHEDULE_CONFIG_H
#define CED_SCHEDULE_CONFIG_H
#ifndef TNUM
#define TNUM 10000
#endif
#ifndef CNUM
#if TNUM == 1000
#define CNUM 16
#elif TNUM == 10000
#define CNUM 160
#elif TNUM == 100000
#define CNUM 1600
#elif TNUM == 1000000
#define CNUM 16000
#else
#error "Unsupported TNUM for the regional industrial benchmark"
#endif
#endif
#ifndef ENUM
#if TNUM == 1000
#define ENUM 4
#elif TNUM == 10000
#define ENUM 40
#elif TNUM == 100000
#define ENUM 400
#elif TNUM == 1000000
#define ENUM 4000
#else
#error "Unsupported TNUM for the regional industrial benchmark"
#endif
#endif
#ifndef DNUM
#if TNUM == 1000
#define DNUM 64
#elif TNUM == 10000
#define DNUM 640
#elif TNUM == 100000
#define DNUM 6400
#elif TNUM == 1000000
#define DNUM 64000
#else
#error "Unsupported TNUM for the regional industrial benchmark"
#endif
#endif
#ifndef MOPT_NUM
#define MOPT_NUM 5
#endif
#ifndef MAXGEN
#define MAXGEN 50
#endif
#ifndef POPSIZE
#define POPSIZE 8
#endif
#ifndef VERBOSE_OUTPUT
#define VERBOSE_OUTPUT 0
#endif
#endif
