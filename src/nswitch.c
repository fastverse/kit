/*
 * kit : Useful R Functions Implemented in C
 * Copyright (C) 2020-2025  Morgan Jacob
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "kit.h"

/* One pair loop for every output/input type combination. PAR is
   OMP_PARALLEL_FOR(nth) for atomic inputs (SET_*_ELT outputs and list inputs
   stay serial). Later pairs overwrite earlier ones, exactly as before. */
#define NS_PAIR_LOOP(OTYPE, CASE, TYPE, PXEXPR, PVEXPR, MATCH, PAR) \
  case CASE: { \
    const TYPE *restrict px = PXEXPR; \
    for (ssize_t i = 0; i < n; ++i) { \
      const OTYPE *restrict pto = (const OTYPE *) DATAPTR_RO(PTR_ETL(args, 2*i+1)); \
      const TYPE *restrict pvalues = PVEXPR; \
      PAR \
      for (ssize_t j = 0; j < len_x; ++j) { \
        if (MATCH) { pans[j] = pto[j & amask[i]]; } \
      } \
    } \
  } break;

#define NS_SERIAL_PAIR(SETFN, CASE, TYPE, PXEXPR, PVEXPR, MATCH) \
  case CASE: { \
    const TYPE *restrict px = PXEXPR; \
    for (ssize_t i = 0; i < n; ++i) { \
      const SEXP *restrict pto = SEXPPTR_RO(PTR_ETL(args, 2*i+1)); \
      const TYPE *restrict pvalues = PVEXPR; \
      for (ssize_t j = 0; j < len_x; ++j) { \
        if (MATCH) { SETFN(ans, j, pto[j & amask[i]]); } \
      } \
    } \
  } break;

#define NS_PX(TYPE) ((const TYPE *) DATAPTR_RO(x))
#define NS_PV(TYPE) ((const TYPE *) DATAPTR_RO(PTR_ETL(args, 2*i)))
#define NS_PAR OMP_PARALLEL_FOR(nth)


SEXP nswitchR(SEXP x, SEXP na, SEXP nthreads, SEXP chkenc, SEXP args) {
  if (!IS_BOOL(chkenc)) {
    error("Argument 'checkEnc' must be TRUE or FALSE and length 1.");
  }
  if (isS4(x)) {
    error("S4 class objects for argument 'x' are not supported.");
  }
  if (isS4(na)) {
    error("S4 class objects for argument 'na' are not supported.");
  }
  int nth = asInteger(nthreads);
  nth = nth > max_thread ? max_thread : (nth < min_thread ? min_thread : nth); //revisit this
  R_len_t n = length(args);
  if (n % 2) {
    error("Received %d inputs; please supply an even number of arguments in ... "
            "consisting of target value, resulting output pairs (in that order). "
            "Note that argument 'default' must be named explicitly (e.g.: default=0)", n);
  }
  n = n / 2;
  if (n == 0) {
    error("Argument '...' must contain at least one value/output pair.");
  }
  const bool pchkenc = asLogical(chkenc);
  const bool nonna = !isNull(na);
  const bool ifact = isFactor(PTR_ETL(args, 1));
  const R_xlen_t len_na = xlength(na);
  const R_xlen_t len_x = xlength(x);
  const SEXPTYPE type0 = UTYPEOF(PTR_ETL(args, 1));
  const SEXPTYPE type1 = UTYPEOF(PTR_ETL(args, 0));
  const SEXPTYPE type_x = UTYPEOF(x);
  if (type_x != type1) {
    error("Type of 'x' and 'values' are different. Please make sure they are the same.");
  }
  SEXP out0c = PROTECT(getAttrib(PTR_ETL(args, 1), R_ClassSymbol));
  SEXP out0l = PROTECT(getAttrib(PTR_ETL(args, 1), R_LevelsSymbol));
  if (nonna) {
    if (len_na != 1 && len_na != len_x) {
      error("Length of 'default' must either be 1 or length of 'x'."); // maybe improve message
    }
    SEXPTYPE tn = UTYPEOF(na);
    if (tn != type0) {
      error("Resulting value is of type %s but 'default' is of type %s. "
              "Please make sure that both arguments have the same type.",
              type2char(type0), type2char(tn));
    }
    if (!R_compute_identical(out0c, PROTECT(getAttrib(na, R_ClassSymbol)), 0)) {
      error("Resulting value has different class than 'default'. "
              "Please make sure that both arguments have the same class.");
    }
    UNPROTECT(1);
    if (ifact) {
      if (!R_compute_identical(out0l, PROTECT(getAttrib(na, R_LevelsSymbol)), 0)) {
        error("Resulting value and 'default' are both type factor but their levels are different.");
      }
      UNPROTECT(1);
    }
  }
  SEXP xclass = getAttrib(x, R_ClassSymbol);
  SEXP xlevels = isFactor(x) ? getAttrib(x, R_LevelsSymbol) : R_NilValue;
  ssize_t *amask = (ssize_t*) R_alloc((size_t) n, sizeof(ssize_t));
  for (ssize_t i=0; i<n;++i) {
    SEXP value_i = PTR_ETL(args, 2*i);
    if (isS4(PTR_ETL(args, 2*i+1))) {
      error("S4 class objects for argument '...' (item %zu) are not supported.", i+1);
    }
    if (type1 != UTYPEOF(value_i)) {
      error("Item 1 and %zu of '...' are not of the same type.",2*i+1);
    }
    if (!R_compute_identical(xclass, PROTECT(getAttrib(value_i, R_ClassSymbol)), 0)) {
      error("Item %zu of '...' and 'x' must have the same class.", 2*i+1);
    }
    UNPROTECT(1);
    if (xlevels != R_NilValue &&
        !R_compute_identical(xlevels, PROTECT(getAttrib(value_i, R_LevelsSymbol)), 0)) {
      error("Item %zu of '...' and 'x' are both factor but their levels are different.", 2*i+1);
    }
    if (xlevels != R_NilValue) UNPROTECT(1);
    if (type0 != UTYPEOF(PTR_ETL(args,2*i+1))) {
      error("Item 2 and %zu of '...' are not of the same type.",2*i+2);
    }
    R_xlen_t len_i = xlength(PTR_ETL(args, 2*i+1));
    if (len_i != len_x && len_i != 1) {
      error("Length of item %zu of '...' is different than 1 and length of 'x'. "
              "Please make sure that all items of 'output' have length 1 or length of 'x'(%zu).",
              2*i+2, len_x);
    }
    if (xlength(PTR_ETL(args, 2*i)) != 1) {
      error("Length of item %zu of '...' is different than 1. Please make sure it has length 1.",2*i+1);
    }
    if (!R_compute_identical(out0c, PROTECT(getAttrib(PTR_ETL(args, 2*i+1), R_ClassSymbol)), 0)) {
      error("Items 2 and  %zu of '...' must have same class.", 2*i+2);
    }
    UNPROTECT(1);
    if (ifact) {
      if (!R_compute_identical(out0l, PROTECT(getAttrib(PTR_ETL(args, 2*i+1), R_LevelsSymbol)), 0)) {
        error("Items 2 and  %zu of '...' are both factor but their levels are different.", 2*i+2);
      }
      UNPROTECT(1);
    }
    amask[i] = len_i>1 ? SSIZE_MAX : 0;
  }
  SEXP xans = R_NilValue, vans = R_NilValue;
  int nprotect = 0;
  bool utfcon = false;
  if (pchkenc && type_x == STRSXP && len_x > 0) {
    if (!isMixEnc(x)) {
      const cetype_t cx = getCharCE(STRING_PTR_RO(x)[0]);
      for (ssize_t i = 0; i < n; ++i) {
        if(cx != getCharCE(STRING_PTR_RO(PTR_ETL(args,2*i))[0])) {
          utfcon = true;
          break;
        }
      }
    } else {
      utfcon = true;
    }
    if (utfcon) {
      xans = PROTECT(enc2UTF8(x));
      vans = PROTECT(allocVector(STRSXP, n));
      nprotect = 2;
      for (ssize_t i = 0; i < n; ++i) {
        SET_STRING_ELT(vans, i, STRING_PTR_RO(enc2UTF8(PTR_ETL(args,2*i)))[0]);
      }
    }
  }
  SEXP ans = PROTECT(allocVector(type0, len_x));
  copyMostAttrib(PTR_ETL(args, 1), ans);
  if (n > 8 && n <= KIT_SWITCH_HASH_MAX_PAIRS && len_x <= INT_MAX && IS_SWITCH_HASH_TYPE(type_x) && IS_VALID_TYPE(type0)) {
    SEXP values = PROTECT(allocVector(type_x, n));
    SEXP outputs = PROTECT(allocVector(VECSXP, n));
    switch (type_x) {
    case LGLSXP: {
      int *restrict pv = LOGICAL(values);
      for (int i = 0; i < n; ++i) pv[i] = LOGICAL(PTR_ETL(args, 2*i))[0];
    } break;
    case INTSXP: {
      int *restrict pv = INTEGER(values);
      for (int i = 0; i < n; ++i) pv[i] = INTEGER(PTR_ETL(args, 2*i))[0];
    } break;
    case REALSXP: {
      double *restrict pv = REAL(values);
      for (int i = 0; i < n; ++i) pv[i] = REAL(PTR_ETL(args, 2*i))[0];
    } break;
    case CPLXSXP: {
      Rcomplex *restrict pv = COMPLEX(values);
      for (int i = 0; i < n; ++i) pv[i] = COMPLEX(PTR_ETL(args, 2*i))[0];
    } break;
    case STRSXP: {
      for (int i = 0; i < n; ++i) {
        SET_STRING_ELT(values, i,
                       STRING_PTR_RO(utfcon ? vans : PTR_ETL(args, 2*i))[0]);
      }
    } break;
    }
    for (int i = 0; i < n; ++i) {
      SET_VECTOR_ELT(outputs, i, PTR_ETL(args, 2*i+1));
    }
    kit_switch_hash(ans, x, values, outputs, na, type_x, VECSXP, len_x, n,
                    len_na, nth, nonna, utfcon, xans, vans);
    UNPROTECT(2);
    UNPROTECT(nprotect + 3);
    return ans;
  }
  switch(type0) {
  case LGLSXP:{
    int *restrict pans = (int *) DATAPTR_RO(ans);
    const int *restrict pna = nonna ? (const int *) DATAPTR_RO(na) : NULL;
    ssize_t namask = len_na>1 ? SSIZE_MAX : 0;
    OMP_PARALLEL_FOR(nth)
    for (ssize_t j=0; j<len_x; ++j) {
      pans[j]= nonna ? pna[j & namask] : NA_LOGICAL;
    }
    switch(type_x) {
    NS_PAIR_LOOP(int, LGLSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(int, INTSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(int, REALSXP, double, NS_PX(double), NS_PV(double), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(int, CPLXSXP, Rcomplex, NS_PX(Rcomplex), NS_PV(Rcomplex), EQUAL_CPLX(px[j], pvalues[0]), NS_PAR)
    NS_PAIR_LOOP(int, STRSXP, SEXP, STRING_PTR_RO(utfcon ? xans : x), (utfcon ? STRING_PTR_RO(vans) + i : STRING_PTR_RO(PTR_ETL(args, 2*i))), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(int, VECSXP, SEXP, SEXPPTR_RO(x), SEXPPTR_RO(PTR_ETL(args, 2*i)), R_compute_identical(px[j],pvalues[0],0), )
    default:
      error("Type %s is not supported for argument 'x'.", type2char(type_x));
    }
  } break;
  case INTSXP:{
    int *restrict pans = (int *) DATAPTR_RO(ans);
    const int *restrict pna = nonna ? (const int *) DATAPTR_RO(na) : NULL;
    ssize_t namask = len_na>1 ? SSIZE_MAX : 0;
    OMP_PARALLEL_FOR(nth)
    for (ssize_t j=0; j<len_x; ++j) {
      pans[j]= nonna ? pna[j & namask] : NA_INTEGER;
    }
    switch(type_x) {
    NS_PAIR_LOOP(int, LGLSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(int, INTSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(int, REALSXP, double, NS_PX(double), NS_PV(double), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(int, CPLXSXP, Rcomplex, NS_PX(Rcomplex), NS_PV(Rcomplex), EQUAL_CPLX(px[j], pvalues[0]), NS_PAR)
    NS_PAIR_LOOP(int, STRSXP, SEXP, STRING_PTR_RO(utfcon ? xans : x), (utfcon ? STRING_PTR_RO(vans) + i : STRING_PTR_RO(PTR_ETL(args, 2*i))), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(int, VECSXP, SEXP, SEXPPTR_RO(x), SEXPPTR_RO(PTR_ETL(args, 2*i)), R_compute_identical(px[j],pvalues[0],0), )
    default:
      error("Type %s is not supported for argument 'x'.", type2char(type_x));
    }
  } break;
  case REALSXP:{
    double *restrict pans = (double *) DATAPTR_RO(ans);
    const double *restrict pna = nonna ? (const double *) DATAPTR_RO(na) : NULL;
    ssize_t namask = len_na>1 ? SSIZE_MAX : 0;
    OMP_PARALLEL_FOR(nth)
    for (ssize_t j=0; j<len_x; ++j) {
      pans[j]= nonna ? pna[j & namask] : NA_REAL;
    }
    switch(type_x) {
    NS_PAIR_LOOP(double, LGLSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(double, INTSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(double, REALSXP, double, NS_PX(double), NS_PV(double), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(double, CPLXSXP, Rcomplex, NS_PX(Rcomplex), NS_PV(Rcomplex), EQUAL_CPLX(px[j], pvalues[0]), NS_PAR)
    NS_PAIR_LOOP(double, STRSXP, SEXP, STRING_PTR_RO(utfcon ? xans : x), (utfcon ? STRING_PTR_RO(vans) + i : STRING_PTR_RO(PTR_ETL(args, 2*i))), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(double, VECSXP, SEXP, SEXPPTR_RO(x), SEXPPTR_RO(PTR_ETL(args, 2*i)), R_compute_identical(px[j],pvalues[0],0), )
    default:
      error("Type %s is not supported for argument 'x'.", type2char(type_x));
    }
  } break;
  case CPLXSXP:{
    Rcomplex *restrict pans = COMPLEX(ans);
    const Rcomplex *restrict pna = nonna ? COMPLEX(na) : NULL;
    ssize_t namask = len_na>1 ? SSIZE_MAX : 0;
    Rcomplex NA_CPLX; NA_CPLX.r = NA_REAL; NA_CPLX.i = NA_REAL;
    OMP_PARALLEL_FOR(nth)
    for (ssize_t j=0; j<len_x; ++j) {
      pans[j]= nonna ? pna[j & namask] : NA_CPLX;
    }
    switch(type_x) {
    NS_PAIR_LOOP(Rcomplex, LGLSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(Rcomplex, INTSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(Rcomplex, REALSXP, double, NS_PX(double), NS_PV(double), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(Rcomplex, CPLXSXP, Rcomplex, NS_PX(Rcomplex), NS_PV(Rcomplex), EQUAL_CPLX(px[j], pvalues[0]), NS_PAR)
    NS_PAIR_LOOP(Rcomplex, STRSXP, SEXP, STRING_PTR_RO(utfcon ? xans : x), (utfcon ? STRING_PTR_RO(vans) + i : STRING_PTR_RO(PTR_ETL(args, 2*i))), px[j] == pvalues[0], NS_PAR)
    NS_PAIR_LOOP(Rcomplex, VECSXP, SEXP, SEXPPTR_RO(x), SEXPPTR_RO(PTR_ETL(args, 2*i)), R_compute_identical(px[j],pvalues[0],0), )
    default:
      error("Type %s is not supported for argument 'x'.", type2char(type_x));
    }
  } break;
  case STRSXP:{
    const SEXP *restrict pna = nonna ? SEXPPTR_RO(na) : NULL;
    ssize_t namask = len_na>1 ? SSIZE_MAX : 0;
    for (ssize_t j=0; j<len_x; ++j) {
      SET_STRING_ELT(ans, j, nonna ? pna[j & namask] : NA_STRING);
    }
    switch(type_x) {
    NS_SERIAL_PAIR(SET_STRING_ELT, LGLSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0])
    NS_SERIAL_PAIR(SET_STRING_ELT, INTSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0])
    NS_SERIAL_PAIR(SET_STRING_ELT, REALSXP, double, NS_PX(double), NS_PV(double), px[j] == pvalues[0])
    NS_SERIAL_PAIR(SET_STRING_ELT, CPLXSXP, Rcomplex, NS_PX(Rcomplex), NS_PV(Rcomplex), EQUAL_CPLX(px[j], pvalues[0]))
    NS_SERIAL_PAIR(SET_STRING_ELT, STRSXP, SEXP, STRING_PTR_RO(utfcon ? xans : x), (utfcon ? STRING_PTR_RO(vans) + i : STRING_PTR_RO(PTR_ETL(args, 2*i))), px[j] == pvalues[0])
    NS_SERIAL_PAIR(SET_STRING_ELT, VECSXP, SEXP, SEXPPTR_RO(x), SEXPPTR_RO(PTR_ETL(args, 2*i)), R_compute_identical(px[j],pvalues[0],0))
    default:
      error("Type %s is not supported for argument 'x'.", type2char(type_x));
    }
  } break;
  case VECSXP:{
    const SEXP *restrict pna = nonna ? SEXPPTR_RO(na) : NULL;
    ssize_t namask = len_na>1 ? SSIZE_MAX : 0;
    for (ssize_t j=0; j<len_x; ++j) {
      if (nonna) {
        SET_VECTOR_ELT(ans, j, pna[j & namask]);
      }
    }
    switch(type_x) {
    NS_SERIAL_PAIR(SET_VECTOR_ELT, LGLSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0])
    NS_SERIAL_PAIR(SET_VECTOR_ELT, INTSXP, int, NS_PX(int), NS_PV(int), px[j] == pvalues[0])
    NS_SERIAL_PAIR(SET_VECTOR_ELT, REALSXP, double, NS_PX(double), NS_PV(double), px[j] == pvalues[0])
    NS_SERIAL_PAIR(SET_VECTOR_ELT, CPLXSXP, Rcomplex, NS_PX(Rcomplex), NS_PV(Rcomplex), EQUAL_CPLX(px[j], pvalues[0]))
    NS_SERIAL_PAIR(SET_VECTOR_ELT, STRSXP, SEXP, STRING_PTR_RO(utfcon ? xans : x), (utfcon ? STRING_PTR_RO(vans) + i : STRING_PTR_RO(PTR_ETL(args, 2*i))), px[j] == pvalues[0])
    NS_SERIAL_PAIR(SET_VECTOR_ELT, VECSXP, SEXP, SEXPPTR_RO(x), SEXPPTR_RO(PTR_ETL(args, 2*i)), R_compute_identical(px[j],pvalues[0],0))
    default:
      error("Type %s is not supported for argument 'x'.", type2char(type_x));
    }
  } break;
  default :
    error("Type %s is not supported for argument 'outputs'", type2char(type0));
  }
  UNPROTECT(nprotect + 3);
  return ans;
}
