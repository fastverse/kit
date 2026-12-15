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

/* One search loop per element type; CMP is the inequality test on ph/pn. */
#define FPOS_VEC_CASE(TAG, CASE, TYPE, PHEXPR, PNEXPR, CMP) \
  case CASE: { \
    const TYPE *restrict ph = PHEXPR; \
    const TYPE *restrict pn = PNEXPR; \
    for (int i = 0; i < lim_x; ++i) { \
      if (i < ti) { continue; } \
      for (int j = 0; j < k; ++j) { if (CMP) goto lbl##TAG; } \
      if (x == cap) { \
        size_t ncap = (size_t) cap * 8; \
        if (ncap > (size_t) capmax / 4) { \
          int *old = prow; \
          REPROTECT(ans = allocVector(INTSXP, capmax), Ians); \
          prow = INTEGER(ans); \
          memcpy(prow, old, (size_t) x * sizeof(int)); \
          R_Free(old); \
          cap = capmax; \
        } else { \
          prow = (int*) R_Realloc(prow, ncap, int); \
          cap = (int) ncap; \
        } \
      } \
      prow[x++] = i + 1; \
      if (pall) { break; } \
      if (poverlap) { ti = i + k; } \
      lbl##TAG:; \
    } \
  } break;

#define FPOS_MAT_CASE(TAG, CASE, TYPE, PHEXPR, PNEXPR, CMP) \
  case CASE: { \
    const TYPE *restrict ph = PHEXPR; \
    const TYPE *restrict pn = PNEXPR; \
    for (i = 0; i < lim_y; ++i) { \
      for (j = 0; j < lim_x; ++j) { \
        id = 1; \
        if (i < ti && j < tj) { continue; } \
        for (p = 0; p < l; ++p) { \
          pos_h = (i+p) * n  + j; \
          pos_n = p * k; \
          for (q = 0; q < k; ++q) { if (CMP) { id = 0; break; } } \
          if (!id) { break; } \
        } \
        if (id) { \
          if (x == cap) { \
            size_t ncap = (size_t) cap * 8; \
            if (ncap > (size_t) sz / 4) { \
              int *oldr = prow; \
              int *oldc = pcol; \
              REPROTECT(ans = allocMatrix(INTSXP, sz, 2), Ians); \
              prow = INTEGER(ans); \
              pcol = INTEGER(ans) + sz; \
              memcpy(prow, oldr, (size_t) x * sizeof(int)); \
              memcpy(pcol, oldc, (size_t) x * sizeof(int)); \
              R_Free(oldr); \
              R_Free(oldc); \
              cap = sz; \
            } else { \
              prow = (int*) R_Realloc(prow, ncap, int); \
              pcol = (int*) R_Realloc(pcol, ncap, int); \
              cap = (int) ncap; \
            } \
          } \
          prow[x] = j + 1; \
          pcol[x++] = i + 1; \
          if (pall) { goto label; } \
          if (poverlap) { ti = i + l; tj = j + k; } \
        } \
      } \
    } \
  } break;


static bool fpos_has_more_than_2_dims(SEXP x) {
  SEXP dim = getAttrib(x, R_DimSymbol);
  return dim != R_NilValue && XLENGTH(dim) > 2;
}

SEXP fposR(SEXP ndle, SEXP hsk, SEXP all, SEXP overlap) {
  SEXP ans = R_NilValue;
  int nprotect = 0;
  if (isS4(hsk) || isS4(ndle)) {
    error("S4 class objects are not supported.");
  }
  if (isDataFrame(ndle) || isDataFrame(hsk)) {
    error("Please note that data.frame(s) are not supported.");
  }
  if (fpos_has_more_than_2_dims(ndle)) {
    error("Arrays with more than 2 dimensions are not supported for argument 'needle'.");
  }
  if (fpos_has_more_than_2_dims(hsk)) {
    error("Arrays with more than 2 dimensions are not supported for argument 'haystack'.");
  }
  if (isMatrix(ndle) || isMatrix(hsk)) {
    ans = PROTECT(fposMatR(ndle, hsk, all, overlap));
    nprotect++;
  } else if (isVector(ndle) && isVector(hsk)) {
    ans = PROTECT(fposVectR(ndle, hsk, all, overlap));
    nprotect++;
  }
  UNPROTECT(nprotect);
  return ans;
}

SEXP fposMatR(SEXP ndle, SEXP hsk, SEXP all, SEXP overlap) {
  if (!IS_BOOL(all)) {
    error("Argument 'all' must be TRUE or FALSE and length 1.");
  }
  if (!IS_BOOL(overlap)) {
    error("Argument 'overlap' must be TRUE or FALSE and length 1.");
  }
  SEXPTYPE thsk = UTYPEOF(hsk);
  SEXPTYPE tndle = UTYPEOF(ndle);
  if (thsk != INTSXP && thsk != REALSXP && thsk != LGLSXP &&
      thsk != CPLXSXP && thsk != STRSXP) {
    error("Type %s for 'haystack' is not supported.", type2char(thsk));
  }
  if (tndle != INTSXP && tndle != REALSXP && tndle != LGLSXP &&
      tndle != CPLXSXP && tndle != STRSXP) {
    error("Type %s for 'needle' is not supported.", type2char(tndle));
  }
  const int n = nrows(hsk);
  const int m = ncols(hsk);
  const int k = nrows(ndle);
  const int l = ncols(ndle);
  if (k > n || l > m) {
    error("One of the dimension of the small matrix is greater than the large matrix.");
  }
  if (m > 0 && n > INT_MAX / m) { // pos_h and pos_n are int
    error("Length of 'haystack' is too large. (Long vector not supported yet)");
  }
  const R_xlen_t lim_x_r = (R_xlen_t)n - k + 1;
  const R_xlen_t lim_y_r = (R_xlen_t)m - l + 1;
  if (lim_x_r > INT_MAX || lim_y_r > INT_MAX ||
      lim_x_r > INT_MAX / lim_y_r) { // search space and loops are int
    error("The search space is too large. (Long vector not supported yet)");
  }
  int nprotect = 0;
  if (thsk != tndle) {
    if (tndle == INTSXP && thsk == REALSXP) {
      ndle = PROTECT(coerceVector(ndle, thsk)); nprotect++;
      tndle = thsk;
    } else if (tndle == REALSXP && thsk == INTSXP) {
      hsk = PROTECT(coerceVector(hsk, tndle)); nprotect++;
      thsk = tndle;
    } else {
      error("Haystack type (%s) and needle type (%s) are different."
              " Please make sure that they have the same type.",
              type2char(thsk), type2char(tndle));
    }
  }
  const int lim_x = (int)lim_x_r;
  const int lim_y = (int)lim_y_r;
  const int sz = lim_x * lim_y;
  int i, j, p, q, id, tj = 0, ti = 0;
  int pos_h = 0, pos_n = 0, x = 0;
  const int pall = !asLogical(all);
  const int poverlap = !asLogical(overlap);
  const int capmax = pall ? 1 : sz;
  int cap = capmax < 16384 ? capmax : 16384;
  SEXP ans = R_NilValue;
  PROTECT_INDEX Ians;
  PROTECT_WITH_INDEX(ans, &Ians);
  int *restrict prow = (int*) R_Calloc((size_t) cap, int);
  int *restrict pcol = (int*) R_Calloc((size_t) cap, int);
  switch(thsk) {
  FPOS_MAT_CASE(lgl, LGLSXP, int, LOGICAL(hsk), LOGICAL(ndle), ph[pos_h + q] != pn[pos_n + q])
  FPOS_MAT_CASE(int, INTSXP, int, INTEGER(hsk), INTEGER(ndle), ph[pos_h + q] != pn[pos_n + q])
  FPOS_MAT_CASE(dbl, REALSXP, double, REAL(hsk), REAL(ndle), !REQUAL(ph[pos_h + q], pn[pos_n + q]))
  FPOS_MAT_CASE(cplx, CPLXSXP, Rcomplex, COMPLEX(hsk), COMPLEX(ndle), !CEQUAL(ph[pos_h + q], pn[pos_n + q]))
  FPOS_MAT_CASE(str, STRSXP, SEXP, STRING_PTR_RO(hsk), STRING_PTR_RO(ndle), ph[pos_h + q] != pn[pos_n + q])
  }
  label:;
  if (x == 0) {
    R_Free(prow);
    R_Free(pcol);
    UNPROTECT(nprotect + 1);
    return R_NilValue;
  }
  if (ans != R_NilValue) {
    if (x == sz) {
      UNPROTECT(nprotect + 1);
      return ans;
    }
    SEXP ans2 = PROTECT(allocMatrix(INTSXP, x, 2)); nprotect++;
    memcpy(INTEGER(ans2), prow, (unsigned)x*sizeof(int));
    memcpy(INTEGER(ans2) + x, pcol, (unsigned)x*sizeof(int));
    UNPROTECT(nprotect + 1);
    return ans2;
  }
  REPROTECT(ans = allocMatrix(INTSXP, x, 2), Ians);
  memcpy(INTEGER(ans), prow, (unsigned)x*sizeof(int));
  memcpy(INTEGER(ans)+x, pcol, (unsigned)x*sizeof(int));
  R_Free(prow);
  R_Free(pcol);
  UNPROTECT(nprotect + 1);
  return ans;
}

SEXP fposVectR(SEXP ndle, SEXP hsk, SEXP all, SEXP overlap) {
  if (!IS_BOOL(all)) {
    error("Argument 'all' must be TRUE or FALSE and length 1.");
  }
  if (!IS_BOOL(overlap)) {
    error("Argument 'overlap' must be TRUE or FALSE and length 1.");
  }
  SEXPTYPE thsk = UTYPEOF(hsk);
  SEXPTYPE tndle = UTYPEOF(ndle);
  if (thsk != INTSXP && thsk != REALSXP && thsk != LGLSXP &&
      thsk != CPLXSXP && thsk != STRSXP) {
    error("Type %s for 'haystack' is not supported.", type2char(thsk));
  }
  if (tndle != INTSXP && tndle != REALSXP && tndle != LGLSXP &&
      tndle != CPLXSXP && tndle != STRSXP) {
    error("Type %s for 'needle' is not supported.", type2char(tndle));
  }
  const R_xlen_t n = xlength(hsk);
  const R_xlen_t k = xlength(ndle);
  if (k > n) {
    error("The 'needle' vector length is greater than the 'haystack' vector length.");
  }
  if (n > INT_MAX || n - k >= INT_MAX) { // i + j, lim_x and stored positions are int
    error("Length of 'haystack' is too large. (Long vector not supported yet)");
  }
  int nprotect = 0;
  if (thsk != tndle) {
    if (tndle == INTSXP && thsk == REALSXP) {
      ndle = PROTECT(coerceVector(ndle, thsk)); nprotect++;
      tndle = thsk;
    } else if (tndle == REALSXP && thsk == INTSXP) {
      hsk = PROTECT(coerceVector(hsk, tndle)); nprotect++;
      thsk = tndle;
    } else {
      error("Haystack type (%s) and needle type (%s) are different."
              " Please make sure that they have the same type.",
              type2char(thsk), type2char(tndle));
    }
  }
  const R_xlen_t lim_x = n - k + 1;
  R_xlen_t ti = 0, x = 0;
  const int pall = !asLogical(all);
  const int poverlap = !asLogical(overlap);
  const int capmax = (int)(pall ? 1 : lim_x);
  int cap = capmax < 16384 ? capmax : 16384;
  SEXP ans = R_NilValue;
  PROTECT_INDEX Ians;
  PROTECT_WITH_INDEX(ans, &Ians);
  int *restrict prow = (int*) R_Calloc((size_t) cap, int);
  switch(thsk) {
  FPOS_VEC_CASE(lgl, LGLSXP, int, LOGICAL(hsk), LOGICAL(ndle), ph[i+j] != pn[j])
  FPOS_VEC_CASE(int, INTSXP, int, INTEGER(hsk), INTEGER(ndle), ph[i+j] != pn[j])
  FPOS_VEC_CASE(dbl, REALSXP, double, REAL(hsk), REAL(ndle), !REQUAL(ph[i+j], pn[j]))
  FPOS_VEC_CASE(cplx, CPLXSXP, Rcomplex, COMPLEX(hsk), COMPLEX(ndle), !CEQUAL(ph[i+j], pn[j]))
  FPOS_VEC_CASE(str, STRSXP, SEXP, STRING_PTR_RO(hsk), STRING_PTR_RO(ndle), ph[i+j] != pn[j])
  }
  if (x == 0) {
    R_Free(prow);
    UNPROTECT(nprotect + 1);
    return R_NilValue;
  }
  if (ans != R_NilValue) {
    if (x == capmax) {
      UNPROTECT(nprotect + 1);
      return ans;
    }
    SEXP ans2 = PROTECT(allocVector(INTSXP, (int)x)); nprotect++;
    memcpy(INTEGER(ans2), prow, (size_t)x*sizeof(int));
    UNPROTECT(nprotect + 1);
    return ans2;
  }
  REPROTECT(ans = allocVector(INTSXP, (int)x), Ians);
  memcpy(INTEGER(ans), prow, (size_t)x*sizeof(int));
  R_Free(prow);
  UNPROTECT(nprotect + 1);
  return ans;
}
