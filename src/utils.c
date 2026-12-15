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
#include <string.h>

SEXP ompEnabledR(void) {
  return omp_enabled ? ScalarLogical(TRUE) : ScalarLogical(FALSE);
}

/* TRUE when s has no byte >= 0x80. Such ASCII strings are always stored in the
   native encoding, so pointer equality is sufficient when matching them. */
bool kit_str_ascii(SEXP s) {
  const unsigned char *p = (const unsigned char *) CHAR(s);
  while (*p) {
    if (*p >= 128) return false;
    ++p;
  }
  return true;
}

/* TRUE when every string in x is ASCII. */
SEXP kitStrsAsciiR(SEXP x) {
  if (TYPEOF(x) != STRSXP) return ScalarLogical(FALSE);
  const R_xlen_t n = XLENGTH(x);
  const SEXP *restrict px = STRING_PTR_RO(x);
  for (R_xlen_t i = 0; i < n; ++i) {
    if (!kit_str_ascii(px[i])) return ScalarLogical(FALSE);
  }
  return ScalarLogical(TRUE);
}

/* TRUE when the non-NA strings in x use more than one declared encoding. */
SEXP kitMixedEncR(SEXP x) {
  if (TYPEOF(x) != STRSXP) return ScalarLogical(FALSE);
  const R_xlen_t n = XLENGTH(x);
  const SEXP *restrict px = STRING_PTR_RO(x);
  bool have = false;
  cetype_t ce = CE_NATIVE;
  for (R_xlen_t i = 0; i < n; ++i) {
    if (px[i] == NA_STRING) continue;
    const cetype_t cur = getCharCE(px[i]);
    if (!have) {
      ce = cur;
      have = true;
    } else if (cur != ce) {
      return ScalarLogical(TRUE);
    }
  }
  return ScalarLogical(FALSE);
}

/* TRUE when the non-NA strings in a and b together use more than one declared
   encoding. */
SEXP kitPairMixedEncR(SEXP a, SEXP b) {
  if (TYPEOF(a) != STRSXP || TYPEOF(b) != STRSXP) return ScalarLogical(FALSE);
  bool have = false;
  cetype_t ce = CE_NATIVE;
  for (int arg = 0; arg < 2; ++arg) {
    const SEXP v = arg == 0 ? a : b;
    const R_xlen_t n = XLENGTH(v);
    const SEXP *restrict pv = STRING_PTR_RO(v);
    for (R_xlen_t i = 0; i < n; ++i) {
      if (pv[i] == NA_STRING) continue;
      const cetype_t cur = getCharCE(pv[i]);
      if (!have) {
        ce = cur;
        have = true;
      } else if (cur != ce) {
        return ScalarLogical(TRUE);
      }
    }
  }
  return ScalarLogical(FALSE);
}

/* TRUE when the string elements of a, b and c use more than one declared
   encoding. NA strings have no text and are ignored. */
static bool kit_mixed_encodings3(SEXP a, SEXP b, SEXP c) {
  bool have = false;
  cetype_t ce = CE_NATIVE;
  for (int arg = 0; arg < 3; ++arg) {
    const SEXP v = arg == 0 ? a : (arg == 1 ? b : c);
    const R_xlen_t n = xlength(v);
    for (R_xlen_t i = 0; i < n; ++i) {
      const SEXP s = STRING_ELT(v, i);
      if (s == NA_STRING) continue;
      const cetype_t cur = getCharCE(s);
      if (!have) {
        ce = cur;
        have = true;
      } else if (cur != ce) {
        return true;
      }
    }
  }
  return false;
}

SEXP setlevelsR(SEXP x, SEXP old_lvl, SEXP new_lvl, SEXP skip_absent) {
  if (!IS_BOOL(skip_absent)) {
    error("Argument 'skip_absent' must be TRUE or FALSE and length 1.");
  }
  if (any_duplicated(old_lvl, FALSE)) {
    error("'old' has duplicated value. Please make sure no duplicated values are introduced.");
  }
  if (any_duplicated(new_lvl, FALSE)) {
    error("'new' has duplicated value. Please make sure no duplicated values are introduced.");
  }
  if (!isFactor(x)) {
    error("'setlevels' must be passed a factor.");
  }
  if (UTYPEOF(old_lvl) != STRSXP) {
    error("Type of 'old' must be character.");
  }
  if (UTYPEOF(new_lvl) != STRSXP) {
    error("Type of 'new' must be character.");
  }
  const R_xlen_t nlvl = xlength(old_lvl);
  if (nlvl != xlength(new_lvl)) {
    error("'old' and 'new' are not the same length.");
  }
  if (nlvl == 0) {
    return x;
  }
  if (nlvl > INT_MAX) { // # nocov
    error("Long vector not supported yet."); // # nocov
  }
  const bool absent = !LOGICAL(skip_absent)[0];
  SEXP xchar0 = getAttrib(x, R_LevelsSymbol);
  const bool conv = kit_mixed_encodings3(xchar0, old_lvl, new_lvl);
  SEXP xchar = PROTECT(conv ? enc2UTF8(xchar0) : xchar0);
  SEXP old = PROTECT(conv ? enc2UTF8(old_lvl) : old_lvl);
  SEXP new = PROTECT(conv ? enc2UTF8(new_lvl) : new_lvl);
  const R_xlen_t nx = xlength(xchar);
  SEXP newlvl = PROTECT(duplicate(xchar));

  // Hash 'old' once so the levels are scanned once. The replacement is built
  // on a copy, so a missing 'old' or a colliding 'new' leaves 'x' untouched.
  size_t M = 256;
  int K = 8;
  while (M < 2U * (size_t) nlvl) {
    M <<= 1;
    K++;
  }
  int *h = (int*) R_Calloc(M, int);
  unsigned char *matched = (unsigned char*) R_Calloc((size_t) nlvl, unsigned char);
  for (R_xlen_t j = 0; j < nlvl; ++j) {
    size_t id = HASH((intptr_t) STRING_ELT(old, j), K);
    while (h[id]) {
      id++; id %= M;
    }
    h[id] = (int) j + 1;
  }
  for (R_xlen_t i = 0; i < nx; ++i) {
    const SEXP lvl = STRING_ELT(xchar, i);
    size_t id = HASH((intptr_t) lvl, K);
    while (h[id]) {
      const int j = h[id] - 1;
      if (STRING_ELT(old, j) == lvl) {
        SET_STRING_ELT(newlvl, i, STRING_ELT(new, j));
        matched[j] = 1;
        break;
      }
      id++; id %= M;
    }
  }
  for (R_xlen_t j = 0; j < nlvl; ++j) {
    if (!matched[j] && absent) {
      R_Free(h);
      R_Free(matched);
      error("Element '%s' of 'old' does not exist in 'x'.", RCHAR(old, j));
    }
  }
  R_Free(h);
  R_Free(matched);
  if (any_duplicated(newlvl, FALSE)) {
    error("'new' introduces duplicated levels in 'x'. Please make sure no duplicated values are introduced.");
  }
  setAttrib(x, R_LevelsSymbol, newlvl);
  UNPROTECT(4);
  return x;
}

SEXP countR(SEXP x, SEXP y) {
  const R_xlen_t len_x = xlength(x);
  const R_xlen_t len_y = xlength(y);
  if (len_y != 1 || isNull(y)) {
    error("Argument 'value' must be non NULL and length 1.");
  }
  SEXPTYPE tx = UTYPEOF(x);
  SEXPTYPE ty = UTYPEOF(y);
  if (tx != ty) {
    error("Type of 'value' (%s) is different than type of 'x' (%s). Please make sure both have the same type.", type2char(ty), type2char(tx));
  }
  if(!R_compute_identical(PROTECT(getAttrib(x, R_ClassSymbol)), PROTECT(getAttrib(y, R_ClassSymbol)), 0)) {
    error("'x' has different class than 'y'. Please make sure that both arguments have the same class.");
  }
  UNPROTECT(2);
  if (isFactor(x)) {
    if (!R_compute_identical(PROTECT(getAttrib(x, R_LevelsSymbol)), PROTECT(getAttrib(y, R_LevelsSymbol)), 0)) {
      error("'x' and 'y' are both type factor but their levels are different.");
    }
    UNPROTECT(2);
  }
  /* Missing values are not values: countNA() is the dedicated counter. */
  switch(tx) {
  case LGLSXP:
    if (LOGICAL(y)[0] == NA_LOGICAL) return ScalarInteger(0);
    break;
  case INTSXP:
    if (INTEGER(y)[0] == NA_INTEGER) return ScalarInteger(0);
    break;
  case REALSXP:
    if (ISNAN(REAL(y)[0])) return ScalarInteger(0);
    break;
  case CPLXSXP:
    if (ISNAN_COMPLEX(COMPLEX(y)[0])) return ScalarInteger(0);
    break;
  case STRSXP:
    if (STRING_ELT(y, 0) == NA_STRING) return ScalarInteger(0);
    break;
  }
  R_xlen_t cnt = 0;
  switch(tx) {
  case LGLSXP: {
    const int *restrict px = LOGICAL(x);
    const int py = LOGICAL(y)[0];
    for (ssize_t i=0; i<len_x; ++i) {
      if (px[i]== py) {
        cnt++;
      }
    }
  } break;
  case INTSXP: {
    const int *restrict px = INTEGER(x);
    const int py = INTEGER(y)[0];
    for (ssize_t i=0; i<len_x; ++i) {
      if (px[i]== py) {
        cnt++;
      }
    }
  } break;
  case REALSXP: {
    const double *restrict px = REAL(x);
    const double py = REAL(y)[0];
    for (ssize_t i=0; i<len_x; ++i) {
      if (px[i]== py) {
        cnt++;
      }
    }
  } break;
  case CPLXSXP: {
    const Rcomplex *restrict px = COMPLEX(x);
    const Rcomplex py = COMPLEX(y)[0];
    for (ssize_t i=0; i<len_x; ++i) {
      if (EQUAL_CPLX(px[i], py)) {
        cnt++;
      }
    }
  } break;
  case STRSXP: {
    const char* py = RCHAR(y, 0);
    for (ssize_t i=0; i<len_x; ++i) {
      if (RCHAR(x, i) == py) cnt++;
    }
  } break;
  default:
    error("Type %s is not supported.", type2char(tx));
  }
  return cnt > INT_MAX ? ScalarReal((double)cnt) : ScalarInteger((int)cnt);
}

SEXP countNAR(SEXP x) {
  const R_xlen_t len_x = xlength(x);
  SEXPTYPE tx = UTYPEOF(x);
  R_xlen_t cnt = 0;
  switch(tx) {
  case NILSXP: break;
  case LGLSXP: {
    const int *restrict px = LOGICAL(x);
    for (ssize_t i=0; i<len_x; ++i) {
      if (px[i]== NA_LOGICAL) {
        cnt++;
      }
    }
  } break;
  case INTSXP: {
    const int *restrict px = INTEGER(x);
    for (ssize_t i=0; i<len_x; ++i) {
      if (px[i]== NA_INTEGER) {
        cnt++;
      }
    }
  } break;
  case REALSXP: {
    const double *restrict px = REAL(x);
    for (ssize_t i=0; i<len_x; ++i) {
      if (ISNAN(px[i])) {
        cnt++;
      }
    }
  } break;
  case CPLXSXP: {
    const Rcomplex *restrict px = COMPLEX(x);
    for (ssize_t i=0; i<len_x; ++i) {
      if (ISNAN_COMPLEX(px[i])) {
        cnt++;
      }
    }
  } break;
  case STRSXP: {
    const SEXP *restrict px = STRING_PTR_RO(x);
    for (ssize_t i=0; i<len_x; ++i) {
      if (px[i] == NA_STRING) {
        cnt++;
      }
    }
  } break;
  case VECSXP: {
    const SEXP *restrict px = SEXPPTR_RO(x);
    SEXP ans = PROTECT(allocVector(VECSXP, len_x));
    for (ssize_t i=0; i<len_x; ++i) {
      SET_VECTOR_ELT(ans, i, countNAR(px[i]));
    }
    UNPROTECT(1);
    return ans;
  } break;
  default:
    error("Type %s is not supported.", type2char(tx));
  }
  return cnt > INT_MAX ? ScalarReal((double)cnt) : ScalarInteger((int)cnt);
}

static bool kit_auto_rownames(SEXP rn) {
  if (rn == R_NilValue) return true;
  if (UTYPEOF(rn) != INTSXP) return false;
  if (ALTREP(rn)) return true;
  const R_xlen_t nrn = XLENGTH(rn);
  for (R_xlen_t j = 0; j < nrn; ++j) {
    if (INTEGER_ELT(rn, j) != j + 1) return false;
  }
  return true;
}

SEXP subSetRowDataFrame(SEXP df, SEXP rws) {
  const SEXP *restrict pdf = SEXPPTR_RO(df);
  const int *restrict prws = INTEGER(rws);
  const R_xlen_t len_df = xlength(df);
  const R_xlen_t len_rws = xlength(rws);
  SEXP dfo = PROTECT(allocVector(VECSXP, len_df));
  DUPLICATE_ATTRIB(dfo, df);
  setAttrib(dfo, R_NamesSymbol, PROTECT(getAttrib(df, R_NamesSymbol)));
  const SEXP rn = getAttrib(df, R_RowNamesSymbol);
  const bool preserve_rn = !kit_auto_rownames(rn);
  SEXP rownam;
  if (preserve_rn) {
    rownam = PROTECT(allocVector(UTYPEOF(rn), len_rws));
    if (UTYPEOF(rn) == STRSXP) {
      for (R_xlen_t j = 0; j < len_rws; ++j) {
        SET_STRING_ELT(rownam, j, STRING_ELT(rn, prws[j]));
      }
    } else {
      const int *restrict prn = INTEGER(rn);
      int *restrict pout = INTEGER(rownam);
      for (R_xlen_t j = 0; j < len_rws; ++j) pout[j] = prn[prws[j]];
    }
  } else {
    rownam = PROTECT(allocVector(INTSXP, 2));
    INTEGER(rownam)[0] = NA_INTEGER;
    INTEGER(rownam)[1] = -(int)len_rws;
  }
  setAttrib(dfo, R_RowNamesSymbol, rownam);
  for (R_xlen_t i = 0; i < len_df; ++i) {
    switch(UTYPEOF(pdf[i])) {
    case LGLSXP : {
      const int *restrict ptmp = LOGICAL(pdf[i]);
      SEXP TYPECOL = PROTECT(allocVector(LGLSXP, len_rws));
      int *restrict pc = LOGICAL(TYPECOL);
      for (R_xlen_t j = 0; j < len_rws; ++j) {
        const int v = ptmp[prws[j]];
        pc[j] = kit_lgl_slot(v) > 1 ? NA_LOGICAL : v;
      }
      copyMostAttrib(pdf[i], TYPECOL);
      SET_VECTOR_ELT(dfo, i, TYPECOL);
      UNPROTECT(1);
    } break;
    case INTSXP : {
      const int *restrict ptmp = INTEGER(pdf[i]);
      SEXP TYPECOL = PROTECT(allocVector(INTSXP, len_rws));
      int *restrict pc = INTEGER(TYPECOL);
      for (R_xlen_t j = 0; j < len_rws; ++j) {
        pc[j] = ptmp[prws[j]];
      }
      copyMostAttrib(pdf[i], TYPECOL);
      SET_VECTOR_ELT(dfo, i, TYPECOL);
      UNPROTECT(1);
    } break;
    case REALSXP : {
      const double *restrict ptmp = REAL(pdf[i]);
      SEXP TYPECOL = PROTECT(allocVector(REALSXP, len_rws));
      double *restrict pc = REAL(TYPECOL);
      for (R_xlen_t j = 0; j < len_rws; ++j) {
        pc[j] = ptmp[prws[j]];
      }
      copyMostAttrib(pdf[i], TYPECOL);
      SET_VECTOR_ELT(dfo, i, TYPECOL);
      UNPROTECT(1);
    } break;
    case CPLXSXP : {
      const Rcomplex *restrict ptmp = COMPLEX(pdf[i]);
      SEXP TYPECOL = PROTECT(allocVector(CPLXSXP, len_rws));
      Rcomplex *restrict pc = COMPLEX(TYPECOL);
      for (R_xlen_t j = 0; j < len_rws; ++j) {
        pc[j] = ptmp[prws[j]];
      }
      copyMostAttrib(pdf[i], TYPECOL);
      SET_VECTOR_ELT(dfo, i, TYPECOL);
      UNPROTECT(1);
    } break;
    case STRSXP : {
      const SEXP *restrict ptmp = STRING_PTR_RO(pdf[i]);
      SEXP TYPECOL = PROTECT(allocVector(STRSXP, len_rws));
      for (R_xlen_t j = 0; j < len_rws; ++j) {
        SET_STRING_ELT(TYPECOL,j, ptmp[prws[j]]);
      }
      copyMostAttrib(pdf[i], TYPECOL);
      SET_VECTOR_ELT(dfo, i, TYPECOL);
      UNPROTECT(1);
    } break;
    default: // # nocov
      error("Type %s is not supported.", type2char(UTYPEOF(pdf[i]))); // # nocov
    }
  }
  UNPROTECT(3);
  return dfo;
}

SEXP subSetRowMatrix(SEXP mat, SEXP rws) {
  const int *restrict prws = INTEGER(rws);
  const int col_mat = ncols(mat);
  const int row_mat = nrows(mat);
  const int len_rws = length(rws);
  SEXP mato;
  switch(UTYPEOF(mat)) {
  case LGLSXP : {
    mato = PROTECT(allocMatrix(LGLSXP, len_rws, col_mat));
    const int *restrict pmat = LOGICAL(mat);
    int *restrict pmato = LOGICAL(mato);
    for (int i = 0; i < col_mat; ++i) {
      for (int j = 0; j < len_rws; ++j) {
        const int v = pmat[(R_xlen_t)prws[j] + (R_xlen_t)row_mat * i];
        pmato[(R_xlen_t)j + (R_xlen_t)len_rws * i] = kit_lgl_slot(v) > 1 ? NA_LOGICAL : v;
      }
    }
  } break;
  case INTSXP : {
    mato = PROTECT(allocMatrix(INTSXP, len_rws, col_mat));
    const int *restrict pmat = INTEGER(mat);
    int *restrict pmato = INTEGER(mato);
    for (int i = 0; i < col_mat; ++i) {
      for (int j = 0; j < len_rws; ++j) {
        pmato[(R_xlen_t)j + (R_xlen_t)len_rws * i] = pmat[(R_xlen_t)prws[j] + (R_xlen_t)row_mat * i];
      }
    }
  } break;
  case REALSXP : {
    mato = PROTECT(allocMatrix(REALSXP, len_rws, col_mat));
    const double *restrict pmat = REAL(mat);
    double *restrict pmato = REAL(mato);
    for (int i = 0; i < col_mat; ++i) {
      for (int j = 0; j < len_rws; ++j) {
        pmato[(R_xlen_t)j + (R_xlen_t)len_rws * i] = pmat[(R_xlen_t)prws[j] + (R_xlen_t)row_mat * i];
      }
    }
  } break;
  case CPLXSXP : {
    mato = PROTECT(allocMatrix(CPLXSXP, len_rws, col_mat));
    const Rcomplex *restrict pmat = COMPLEX(mat);
    Rcomplex *restrict pmato = COMPLEX(mato);
    for (int i = 0; i < col_mat; ++i) {
      for (int j = 0; j < len_rws; ++j) {
        pmato[(R_xlen_t)j + (R_xlen_t)len_rws * i] = pmat[(R_xlen_t)prws[j] + (R_xlen_t)row_mat * i];
      }
    }
  } break;
  case STRSXP : {
    mato = PROTECT(allocMatrix(STRSXP, len_rws, col_mat));
    const SEXP *restrict pmat = STRING_PTR_RO(mat);
    for (int i = 0; i < col_mat; ++i) {
      for (int j = 0; j < len_rws; ++j) {
        SET_STRING_ELT(mato, (R_xlen_t)j + (R_xlen_t)len_rws * i, pmat[(R_xlen_t)prws[j] + (R_xlen_t)row_mat * i]);
      }
    }
  } break;
  default: // # nocov
    error("Type %s is not supported.", type2char(UTYPEOF(mat))); // # nocov
  }
  SEXP dn = getAttrib(mat, R_DimNamesSymbol);
  if (dn != R_NilValue) {
    SEXP rowdn = XLENGTH(dn) > 0 ? VECTOR_ELT(dn, 0) : R_NilValue;
    if (rowdn == R_NilValue) {
      setAttrib(mato, R_DimNamesSymbol, dn);
    } else {
      SEXP newdn = PROTECT(allocVector(VECSXP, XLENGTH(dn)));
      SEXP newrows = PROTECT(allocVector(STRSXP, len_rws));
      for (int j = 0; j < len_rws; ++j) {
        SET_STRING_ELT(newrows, j, STRING_ELT(rowdn, prws[j]));
      }
      SET_VECTOR_ELT(newdn, 0, newrows);
      for (R_xlen_t j = 1; j < XLENGTH(dn); ++j) {
        SET_VECTOR_ELT(newdn, j, VECTOR_ELT(dn, j));
      }
      setAttrib(mato, R_DimNamesSymbol, newdn);
      UNPROTECT(2);
    }
  }
  UNPROTECT(1);
  return mato;
}
// This function does not do any check
SEXP addColToDataFrame(SEXP df, SEXP mcol, SEXP coln) {
  const R_xlen_t len_df = xlength(df);
  const R_xlen_t len_col = xlength(mcol);
  SEXP dfo = R_NilValue;
  if (UTYPEOF(mcol) != VECSXP) {
    dfo = PROTECT(allocVector(VECSXP, len_df + 1));
	  for (int i = 0; i < len_df; ++i) {
      SET_VECTOR_ELT(dfo, i, VECTOR_ELT(df, i));
    }
    SET_VECTOR_ELT(dfo, len_df, mcol);
    classgets(dfo, STR_DF);
    SEXP nam = PROTECT(allocVector(STRSXP, len_df + 1));
    SEXP oldnam = PROTECT(getAttrib(df, R_NamesSymbol));
    for (int i = 0; i < len_df; ++i) {
      SET_STRING_ELT(nam, i, STRING_ELT(oldnam, i));
    }
    SET_STRING_ELT(nam, len_df, STRING_ELT(coln, 0));
    namesgets(dfo, nam);
    SEXP rownam = PROTECT(allocVector(INTSXP, 2));
    INTEGER(rownam)[0] = NA_INTEGER;
    INTEGER(rownam)[1] = -(int)len_col;
	  setAttrib(dfo, R_RowNamesSymbol, rownam);
  } else {
    const R_xlen_t len_row = xlength(VECTOR_ELT(df, 0));// # nocov start
	  dfo = PROTECT(allocVector(VECSXP, len_df + len_col));
    for (int i = 0; i < len_df; ++i) {
      SET_VECTOR_ELT(dfo, i, VECTOR_ELT(df, i));
    }
    for (int i = 0; i < len_col; ++i) {
      SET_VECTOR_ELT(dfo, len_df + i, VECTOR_ELT(mcol, i));
    }
    classgets(dfo, STR_DF);
    SEXP nam = PROTECT(allocVector(STRSXP, len_df + len_col));
    SEXP oldnam = PROTECT(getAttrib(df, R_NamesSymbol));
    for (int i = 0; i < len_df; ++i) {
      SET_STRING_ELT(nam, i, STRING_ELT(oldnam, i));
    }
    for (int i = 0; i < len_col; ++i) {
      SET_STRING_ELT(nam, len_df + i, STRING_ELT(coln, i));
    }
    namesgets(dfo, nam);
    SEXP rownam = PROTECT(allocVector(INTSXP, 2));
    INTEGER(rownam)[0] = NA_INTEGER;
    INTEGER(rownam)[1] = -(int)len_row;
	  setAttrib(dfo, R_RowNamesSymbol, rownam);// # nocov end
  }
  const SEXP drn = getAttrib(df, R_RowNamesSymbol);
  if (!kit_auto_rownames(drn)) {
    setAttrib(dfo, R_RowNamesSymbol, drn);
  }
  UNPROTECT(4);
  return dfo;
}

// Try to improve this by removing element in the loop or initilising at 0 
SEXP countOccurR(SEXP x) { // can be improved for factors
  if (isDataFrame(x)) {
    SEXP ans = PROTECT(countOccurDataFrameR(x));
    UNPROTECT(1);
    return ans;
  }
  if (isArray(x)) {
    error("Array are not yet supported.");
  }
  const R_xlen_t n = xlength(x);
  const SEXPTYPE tx = UTYPEOF(x);
  if (isFactor(x) || tx == LGLSXP) {
    /* Counting by code: O(levels) memory instead of a 2n hash table plus two
       n-length arrays, same first-occurrence order as the generic path.
       Invalid factor/logical codes collapse into the NA slot, like funique(). */
    if (n >= 1073741824) {
      error("Length of 'x' is too large. (Long vector not supported yet)"); // # nocov
    }
    const bool isfact = isFactor(x);
    const R_xlen_t nlev = isfact ? XLENGTH(getAttrib(x, R_LevelsSymbol)) : 0;
    const R_xlen_t nslot = isfact ? nlev + 1 : 3;
    int *restrict cnt = (int*) R_Calloc(nslot, int);
    int *restrict order = (int*) R_Calloc(nslot, int);
    const int *restrict px = INTEGER(x);
    R_xlen_t distinct = 0;
    for (R_xlen_t i = 0; i < n; ++i) {
      const int cs = isfact ? (((unsigned) px[i] > (unsigned) nlev) ? 0 : px[i])
                            : kit_lgl_slot(px[i]);
      if (cnt[cs] == 0) order[distinct++] = cs;
      cnt[cs]++;
    }
    SEXP ans_f = PROTECT(allocVector(VECSXP, 2));
    SEXP var = PROTECT(allocVector(tx, distinct));
    SEXP cnts = PROTECT(allocVector(INTSXP, distinct));
    int *restrict pvar = INTEGER(var);
    int *restrict pcnts = INTEGER(cnts);
    for (R_xlen_t d = 0; d < distinct; ++d) {
      const int cs = order[d];
      pcnts[d] = cnt[cs];
      pvar[d] = isfact ? (cs == 0 ? NA_INTEGER : cs) : (cs == 2 ? NA_LOGICAL : cs);
    }
    SET_VECTOR_ELT(ans_f, 0, var);
    SET_VECTOR_ELT(ans_f, 1, cnts);
    R_Free(cnt);
    R_Free(order);
    copyMostAttrib(x, var);
    classgets(ans_f, STR_DF);
    SEXP nam = PROTECT(allocVector(STRSXP, 2));
    SET_STRING_ELT(nam, 0, mkChar("Variable"));
    SET_STRING_ELT(nam, 1, mkChar("Count"));
    namesgets(ans_f, nam);
    SEXP rownam = PROTECT(allocVector(INTSXP, 2));
    INTEGER(rownam)[0] = NA_INTEGER;
    INTEGER(rownam)[1] = -(int)distinct;
    setAttrib(ans_f, R_RowNamesSymbol, rownam);
    UNPROTECT(5);
    return ans_f;
  }
  int K;
  size_t M;
  if (tx == INTSXP || tx == STRSXP || tx == REALSXP || tx == CPLXSXP ) {
    if(n >= 1073741824) {
      error("Length of 'x' is too large. (Long vector not supported yet)"); // # nocov
    }
    const size_t n2 = 2U * (size_t) n;
    M = 256;
    K = 8;
    while (M < n2) {
      M *= 2;
      K++;
    }
  } else {
    error("Type %s is not supported.", type2char(tx));
  }
  R_xlen_t count = 0;
  int *restrict h = (int*)R_Calloc(M, int);
  int *restrict pans_l = (int*)R_Calloc((size_t) n, int);
  int *restrict pans_ct = (int*)R_Calloc((size_t) n, int);
  SEXP ans_f = PROTECT(allocVector(VECSXP, 2));
  switch (tx) {
  case INTSXP: { // think about factor and levels number
    const int *restrict px = INTEGER(x);
    size_t id = 0;
    for (int i = 0; i < n; ++i) {
      id = (px[i] == NA_INTEGER) ? 0 : HASH(px[i], K);
      while (h[id]) {
        if (px[h[id]-1]==px[i]) {
          pans_ct[h[id]-1]++;
          goto ibl;
        }
        id++; id %= M; // # nocov
      }
      h[id] = (int) i + 1;
      pans_l[i]++;
      pans_ct[i] = 1;
      count++;
      ibl:;
    }
    SET_VECTOR_ELT(ans_f, 0, PROTECT(allocVector(tx, count)));
    SET_VECTOR_ELT(ans_f, 1, PROTECT(allocVector(INTSXP, count)));
    R_xlen_t ct = 0;
    int *restrict py = INTEGER(PTR_ETL(ans_f, 0));
    int *restrict pw = INTEGER(PTR_ETL(ans_f, 1));
    for (int i = 0; ct < count; ++i) {
      if (pans_l[i]) {
        pw[ct] = pans_ct[i];
        py[ct++] = px[i];
      }
    }
  } break;
  case REALSXP: {
    const double *restrict px = REAL(x);
    size_t id = 0;
    union uno tpv;
    for (int i = 0; i < n; ++i) {
      tpv.u64 = kit_real_bits(px[i]);
      id = HASH(tpv.u[0] + tpv.u[1], K);
      while (h[id]) {
        if (REQUAL(px[h[id] - 1], px[i])) {
          pans_ct[h[id]-1]++;
          goto rbl;
        }
        id++; id %= M; // # nocov
      }
      h[id] = (int) i + 1;
      pans_l[i]++;
      pans_ct[i] = 1;
      count++;
      rbl:;
    }
    SET_VECTOR_ELT(ans_f, 0, PROTECT(allocVector(tx, count)));
    SET_VECTOR_ELT(ans_f, 1, PROTECT(allocVector(INTSXP, count)));
    R_xlen_t ct = 0;
    double *restrict py = REAL(PTR_ETL(ans_f, 0));
    int *restrict pw = INTEGER(PTR_ETL(ans_f, 1));
    for (int i = 0; ct < count; ++i) {
      if (pans_l[i]) {
        pw[ct] = pans_ct[i];
        py[ct++] = px[i];
      }
    }
  } break;
  case CPLXSXP: {
    const Rcomplex *restrict px = COMPLEX(x);
    size_t id = 0;
    unsigned int u;
    union uno tpv;
    Rcomplex tmp;
    for (int i = 0; i < n; ++i) {
      tmp.r = (px[i].r == 0.0) ? 0.0 : px[i].r;
      tmp.i = (px[i].i == 0.0) ? 0.0 : px[i].i;
      if (C_IsNA(tmp)) {
        tmp.r = tmp.i = NA_REAL;
      } else if (C_IsNaN(tmp)) {
        tmp.r = tmp.i = R_NaN;
      }
      tpv.d = tmp.r;
      u = tpv.u[0] ^ tpv.u[1];
      tpv.d = tmp.i;
      u ^= tpv.u[0] ^ tpv.u[1];
      id = HASH(u, K);
      while (h[id]) {
        if (CEQUAL(px[h[id]-1],px[i])) {
          pans_ct[h[id]-1]++;
          goto cbl;
        }
        id++; id %= M;
      }
      h[id] = (int) i + 1;
      pans_l[i]++;
      pans_ct[i] = 1;
      count++;
      cbl:;
    }
    SET_VECTOR_ELT(ans_f, 0, PROTECT(allocVector(tx, count)));
    SET_VECTOR_ELT(ans_f, 1, PROTECT(allocVector(INTSXP, count)));
    R_xlen_t ct = 0;
    Rcomplex *restrict py = COMPLEX(PTR_ETL(ans_f, 0));
    int *restrict pw = INTEGER(PTR_ETL(ans_f, 1));
    for (int i = 0; ct < count; ++i) {
      if (pans_l[i]) {
        pw[ct] = pans_ct[i];
        py[ct++] = px[i];
      }
    }
  } break;
  case STRSXP: {
    const SEXP *restrict px = STRING_PTR_RO(x);
    size_t id = 0;
    for (int i = 0; i < n; ++i) {
      id = HASH(((intptr_t) px[i] & 0xffffffff), K);
      while (h[id]) {
        if (px[h[id]-1]==px[i]) {
          pans_ct[h[id]-1]++;
          goto sbl;
        }
        id++; id %= M; // # nocov
      }
      h[id] = (int) i + 1;
      pans_l[i]++;
      pans_ct[i] = 1;
      count++;
      sbl:;
    }
    SET_VECTOR_ELT(ans_f, 0, PROTECT(allocVector(tx, count)));
    SET_VECTOR_ELT(ans_f, 1, PROTECT(allocVector(INTSXP, count)));
    R_xlen_t ct = 0;
    int *restrict pw = INTEGER(PTR_ETL(ans_f, 1));
    SEXP p0 = PTR_ETL(ans_f, 0);
    for (int i = 0; ct < count; ++i) {
      if (pans_l[i]) {
        pw[ct] = pans_ct[i];
        SET_STRING_ELT(p0, ct++, px[i]);
      }
    }
  } break;
  }
  R_Free(h);
  R_Free(pans_l);
  R_Free(pans_ct);
  copyMostAttrib(x, PTR_ETL(ans_f, 0));
  classgets(ans_f, STR_DF);
  SEXP nam = PROTECT(allocVector(STRSXP, 2));
  SET_STRING_ELT(nam, 0, mkChar("Variable"));
  SET_STRING_ELT(nam, 1, mkChar("Count"));
  namesgets(ans_f, nam);
  SEXP rownam = PROTECT(allocVector(INTSXP, 2));
  INTEGER(rownam)[0] = NA_INTEGER;
  INTEGER(rownam)[1] = -(int)count;
  setAttrib(ans_f, R_RowNamesSymbol, rownam);
  UNPROTECT(5);
  return ans_f;
}

SEXP countOccurDataFrameR(SEXP x) { // move to matrix if possible (change hash algo)
  const SEXP *restrict px = SEXPPTR_RO(x);
  const R_xlen_t len_x = xlength(x);
  if (len_x == 0) {
    error("Data frame has no columns.");
  }
  R_xlen_t len_i = kit_data_frame_nrows(x);
  if (len_i == 0 && len_x > 0) len_i = xlength(px[0]);
  if (len_i > INT_MAX || len_i > INT_MAX / len_x) {
    error("Length of 'x' is too large. (Long vector not supported yet)");
  }
  kit_check_df_columns(x, len_i);
  SEXP mlv = PROTECT(allocMatrix(INTSXP, (int)len_i, (int)len_x));
  for (R_xlen_t i = 0; i < len_x; ++i) {
    memcpy(INTEGER(mlv)+i*len_i, INTEGER(PROTECT(dupVecIndexOnlyR(px[i]))), (size_t)len_i*sizeof(int));
  }
  UNPROTECT((int)len_x);
  const size_t n2 = 2U * (size_t) len_i;
  size_t M = 256;
  int K = 8;
  while (M < n2) {
    M *= 2;
    K++;
  }
  R_xlen_t count = 0;
  int *restrict h = (int*)R_Calloc(M, int);
  int *restrict pans_l = (int*)R_Calloc((size_t) len_i, int);
  int *restrict pans_ct = (int*)R_Calloc((size_t) len_i, int);
  const int *restrict v = INTEGER(mlv);
  size_t id = 0;
  for (R_xlen_t i = 0; i < len_i; ++i) {
    id = kit_hash_rows_int_raw(v, i, len_i, len_x, K);
    while (h[id]) {
      for (R_xlen_t j = 0; j < len_x; ++j) {
        if (v[h[id]-1+j*len_i] != v[i+j*len_i]) {
          goto label1;
        }
      }
      pans_ct[h[id]-1]++;
      goto label2;
      label1:;
      id++; id %= M;
    }
    h[id] = (int) i + 1;
    pans_l[i]++;
    pans_ct[i] = 1;
    count++;
    label2:;
  }
  R_Free(h);
  SEXP indx = PROTECT(allocVector(INTSXP, count));
  SEXP cntr = PROTECT(allocVector(INTSXP, count));
  R_xlen_t ct = 0;
  int *restrict py = INTEGER(indx);
  int *restrict pw = INTEGER(cntr);
  for (int i = 0; ct < count; ++i) {
    if (pans_l[i]) {
      pw[ct] = pans_ct[i];
      py[ct++] = i;
    }
  }
  R_Free(pans_l);
  R_Free(pans_ct);
  SEXP output = PROTECT(addColToDataFrame(PROTECT(subSetRowDataFrame(x, indx)),cntr, PROTECT(mkString("Count"))));
  UNPROTECT(6);
  return output;
}

// All columns must be of the same type
SEXP dfToMatrix(SEXP df) {
  const SEXP *restrict px = SEXPPTR_RO(df);
  const R_xlen_t len_x = xlength(df);
  const R_xlen_t len_i = xlength(px[0]);
  const SEXPTYPE tx = UTYPEOF(px[0]);
  if (len_x > 0 && len_i > INT_MAX / len_x) { // the flat index j + i*len_i overflows int below
    error("Length of 'x' is too large. (Long vector not supported yet)");
  }
  SEXP mlv = PROTECT(allocMatrix(tx, (int)len_i, (int)len_x));
  switch(tx) {
  case LGLSXP :{
    int *restrict pmlv = LOGICAL(mlv);
    for (int i = 0; i < len_x; ++i) {
      const int *restrict ppx = LOGICAL(px[i]);
      const int ct = i*len_i;
      for (int j = 0; j < len_i; ++j) {
        pmlv[j+ct] = ppx[j];
      }
    }
  } break;
  case INTSXP :{
    int *restrict pmlv = INTEGER(mlv);
    for (int i = 0; i < len_x; ++i) {
      const int *restrict ppx = INTEGER(px[i]);
      const int ct = i*len_i;
      for (int j = 0; j < len_i; ++j) {
        pmlv[j+ct] = ppx[j];
      }
    }
  } break;
  case REALSXP :{
    double *restrict pmlv = REAL(mlv);
    for (int i = 0; i < len_x; ++i) {
      const double *restrict ppx = REAL(px[i]);
      const int ct = i*len_i;
      for (int j = 0; j < len_i; ++j) {
        pmlv[j+ct] = ppx[j];
      }
    }
  } break;
  case CPLXSXP :{
    Rcomplex *restrict pmlv = COMPLEX(mlv);
    for (int i = 0; i < len_x; ++i) {
      const Rcomplex *restrict ppx = COMPLEX(px[i]);
      const int ct = i*len_i;
      for (int j = 0; j < len_i; ++j) {
        pmlv[j+ct] = ppx[j];
      }
    }
  } break;
  case STRSXP :{
    for (int i = 0; i < len_x; ++i) {
      const SEXP *restrict ppx = STRING_PTR_RO(px[i]);
      const int ct = i*len_i;
      for (int j = 0; j < len_i; ++j) {
        SET_STRING_ELT(mlv, j+ct, ppx[j]);
      }
    }
  } break;
  }
  UNPROTECT(1);
  return mlv;
}

bool isMixEnc(SEXP x) {
  const R_xlen_t len = xlength(x);
  if (len <= 1) return false; // length-0/1 cannot be mixed; also avoids px[0] OOB on empty
  const SEXP *px = STRING_PTR_RO(x);
  const cetype_t ces = getCharCE(px[0]);
  for (R_xlen_t i = 1; i < len; ++i)
    if(getCharCE(px[i]) != ces)
      return true;
  return false;
}

SEXP enc2UTF8(SEXP x) {
  const R_xlen_t len = xlength(x);
  if (len == 0) return x; // avoid px[0] OOB on empty input
  const SEXP *px = STRING_PTR_RO(x);
  bool all_utf8 = true;
  for (R_xlen_t i = 0; i < len; ++i) {
    if (px[i] != NA_STRING && getCharCE(px[i]) != CE_UTF8) {
      all_utf8 = false;
      break;
    }
  }
  if (all_utf8) return x;
  SEXP ans = PROTECT(allocVector(STRSXP, len));
  for (R_xlen_t i = 0; i < len; ++i) {
    SET_STRING_ELT(ans, i, px[i] == NA_STRING ? NA_STRING :
                   mkCharCE(translateCharUTF8(px[i]), CE_UTF8));
  }
  UNPROTECT(1);
  return ans;
}
