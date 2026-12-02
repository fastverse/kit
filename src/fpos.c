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
  const int outcap = pall ? 1 : sz;
  SEXP col = PROTECT(allocVector(INTSXP, outcap)); nprotect++;
  SEXP row = PROTECT(allocVector(INTSXP, outcap)); nprotect++;
  int *restrict pcol = INTEGER(col);
  int *restrict prow = INTEGER(row);
  switch(thsk) {
  case LGLSXP: {
    const int *restrict int_h = LOGICAL(hsk);
    const int *restrict int_n = LOGICAL(ndle);
    for (i = 0; i < lim_y; ++i) {
      for (j = 0; j < lim_x; ++j) {
        id = 1;
        if (i < ti && j < tj) {
          continue;
        }
        for (p = 0; p < l; ++p) {
          pos_h = (i+p) * n  + j;
          pos_n = p * k;
          for (q = 0; q < k; ++q) {
            if (int_h[pos_h + q] != int_n[pos_n + q]) {
              id = 0;
              break;
            }
          }
          if (!id) {
            break;
          }
        }
        if (id) {
          prow[x] = j + 1;
          pcol[x++] = i + 1;
          if (pall) {
            goto label;
          }
          if (poverlap) {
            ti = i + l;
            tj = j + k;
          }
        }
      }
    }
  } break;
  case INTSXP: {
    const int *restrict int_h = INTEGER(hsk);
    const int *restrict int_n = INTEGER(ndle);
    for (i = 0; i < lim_y; ++i) {
      for (j = 0; j < lim_x; ++j) {
        id = 1;
        if (i < ti && j < tj) {
          continue;
        }
        for (p = 0; p < l; ++p) {
          pos_h = (i+p) * n  + j;
          pos_n = p * k;
          for (q = 0; q < k; ++q) {
            if (int_h[pos_h + q] != int_n[pos_n + q]) {
              id = 0;
              break;
            }
          }
          if (!id) {
            break;
          }
        }
        if (id) {
          prow[x] = j + 1;
          pcol[x++] = i + 1;
          if (pall) {
            goto label;
          }
          if (poverlap) {
            ti = i + l;
            tj = j + k;
          }
        }
      }
    }
  } break;
  case REALSXP: {
    const double *restrict dbl_h = REAL(hsk);
    const double *restrict dbl_n = REAL(ndle);
    for (i = 0; i < lim_y; ++i) {
      for (j = 0; j < lim_x; ++j) {
        id = 1;
        if (i < ti && j < tj) {
          continue;
        }
        for (p = 0; p < l; ++p)
        {
          pos_h = (i+p) * n  + j;
          pos_n = p * k;
          for (q = 0; q < k; ++q) {
            if (!REQUAL(dbl_h[pos_h + q], dbl_n[pos_n + q])) {
              id = 0;
              break;
            }
          }
          if (!id) {
            break;
          }
        }
        if (id) {
          prow[x] = j + 1;
          pcol[x++] = i + 1;
          if (pall) {
            goto label;
          }
          if (poverlap) {
            ti = i + l;
            tj = j + k;
          }
        }
      }
    }
  } break;
  case CPLXSXP: {
    const Rcomplex *restrict cpl_h = COMPLEX(hsk);
    const Rcomplex *restrict cpl_n = COMPLEX(ndle);
    for (i = 0; i < lim_y; ++i) {
      for (j = 0; j < lim_x; ++j) {
        id = 1;
        if (i < ti && j < tj) {
          continue;
        }
        for (p = 0; p < l; ++p) {
          pos_h = (i+p) * n  + j;
          pos_n = p * k;
          for (q = 0; q < k; ++q) {
            if (!CEQUAL(cpl_h[pos_h + q], cpl_n[pos_n + q])) {
              id = 0;
              break;
            }
          }
          if (!id) {
            break;
          }
        }
        if (id) {
          prow[x] = j + 1;
          pcol[x++] = i + 1;
          if (pall) {
            goto label;
          }
          if (poverlap) {
            ti = i + l;
            tj = j + k;
          }
        }
      }
    }
  } break;
  case STRSXP: {
    for (i = 0; i < lim_y; ++i) {
    for (j = 0; j < lim_x; ++j) {
      id = 1;
      if (i < ti && j < tj) {
        continue;
      }
      for (p = 0; p < l; ++p) {
        pos_h = (i+p) * n  + j;
        pos_n = p * k;
        for (q = 0; q < k; ++q) {
          if (RCHAR(hsk, pos_h + q) != RCHAR(ndle, pos_n + q)) {
            id = 0;
            break;
          }
        }
        if (!id) {
          break;
        }
      }
      if (id) {
        prow[x] = j + 1;
        pcol[x++] = i + 1;
        if (pall) {
          goto label;
        }
        if (poverlap) {
          ti = i + l;
          tj = j + k;
        }
      }
    }
  }
  } break;
  }
  label:;
  if (x == 0) {
    UNPROTECT(nprotect);
    return R_NilValue;
  }
  SEXP ans = PROTECT(allocMatrix(INTSXP, x, 2)); nprotect++;
  memcpy(INTEGER(ans), prow, (unsigned)x*sizeof(int));
  memcpy(INTEGER(ans)+x, pcol, (unsigned)x*sizeof(int));
  UNPROTECT(nprotect);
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
  const R_xlen_t outcap = pall ? 1 : lim_x;
  SEXP row = PROTECT(allocVector(INTSXP, outcap)); nprotect++;
  int *restrict prow = INTEGER(row);
  switch(thsk) {
  case LGLSXP: {
    const int *restrict int_h = LOGICAL(hsk);
    const int *restrict int_n = LOGICAL(ndle);
    for (int i = 0; i < lim_x; ++i) {
      if (i < ti) {
        continue;
      }
      for (int j = 0; j < k; ++j) {
        if (int_h[i+j] != int_n[j]) {
          goto lbl;
        }
      }
      prow[x++] = i + 1;
      if (pall) {
        break;
      }
      if (poverlap) {
        ti = i + k;
      }
      lbl:;
    }
  } break;
  case INTSXP: {
    const int *restrict int_h = INTEGER(hsk);
    const int *restrict int_n = INTEGER(ndle);
    for (int i = 0; i < lim_x; ++i) {
      if (i < ti) {
        continue;
      }
      for (int j = 0; j < k; ++j) {
        if (int_h[i+j] != int_n[j]) {
          goto lbi;
        }
      }
      prow[x++] = i + 1;
      if (pall) {
        break;
      }
      if (poverlap) {
        ti = i + k;
      }
      lbi:;
    }
  } break;
  case REALSXP: {
    const double *restrict dbl_h = REAL(hsk);
    const double *restrict dbl_n = REAL(ndle);
    for (int i = 0; i < lim_x; ++i) {
      if (i < ti) {
        continue;
      }
      for (int j = 0; j < k; ++j) {
        if (!REQUAL(dbl_h[i+j], dbl_n[j])) {
          goto lbr;
        }
      }
      prow[x++] = i + 1;
      if (pall) {
        break;
      }
      if (poverlap) {
        ti = i + k;
      }
      lbr:;
    }
  } break;
  case CPLXSXP: {
    const Rcomplex *restrict cpl_h = COMPLEX(hsk);
    const Rcomplex *restrict cpl_n = COMPLEX(ndle);
    for (int i = 0; i < lim_x; ++i) {
      if (i < ti) {
        continue;
      }
      for (int j = 0; j < k; ++j) {
        if (!CEQUAL(cpl_h[i+j], cpl_n[j])) {
          goto lbc;
        }
      }
      prow[x++] = i + 1;
      if (pall) {
        break;
      }
      if (poverlap) {
        ti = i + k;
      }
      lbc:;
    }
  } break;
  case STRSXP: {
    for (int i = 0; i < lim_x; ++i) {
      if (i < ti) {
        continue;
      }
      for (int j = 0; j < k; ++j) {
        if (RCHAR(hsk, i+j) != RCHAR(ndle, j)) {
          goto lbs;
        }
      }
      prow[x++] = i + 1;
      if (pall) {
        break;
      }
      if (poverlap) {
        ti = i + k;
      }
      lbs:;
    }
  } break;
  }
  if (x == 0) {
    UNPROTECT(nprotect);
    return R_NilValue;
  }
  SEXP ans = PROTECT(allocVector(INTSXP, x)); nprotect++;
  memcpy(INTEGER(ans), prow, (unsigned)x*sizeof(int));
  UNPROTECT(nprotect);
  return ans;
}
