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

#define IIF_LOOP(a, b, n)   OMP_PARALLEL_FOR(nth)                                                  \
for (ssize_t i=0; i<len_l; ++i) {                                                                  \
  pans[i] = pl[i]==0 ? b : (pl[i]==1 ? a : n);                                                     \
}                                                                                                  \

#define IIF_LOGIC(x) if(len_a>1) {                                                                 \
if(len_b>1) {                                                                                      \
  if(len_na>1) {                                                                                   \
    IIF_LOOP(pa[i], pb[i], pna[i])                                                                 \
  } else {                                                                                         \
    IIF_LOOP(pa[i], pb[i], pna[0])                                                                 \
  }                                                                                                \
} else {                                                                                           \
  if(len_na>1) {                                                                                   \
    IIF_LOOP(pa[i], pb[0], pna[i])                                                                 \
  } else {                                                                                         \
    IIF_LOOP(pa[i], pb[0], pna[0])                                                                 \
  }                                                                                                \
}                                                                                                  \
} else {                                                                                           \
  if(len_b>1) {                                                                                    \
    if(len_na>1) {                                                                                 \
      IIF_LOOP(pa[0], pb[i], pna[i])                                                               \
    } else {                                                                                       \
      IIF_LOOP(pa[0], pb[i], pna[0])                                                               \
    }                                                                                              \
  } else {                                                                                         \
    if(len_na>1) {                                                                                 \
      IIF_LOOP(pa[0], pb[0], pna[i])                                                               \
    } else {                                                                                       \
      IIF_LOOP(pa[0], pb[0], pna[0])                                                               \
    }                                                                                              \
  }                                                                                                \
}                                                                                                  \
} else {                                                                                           \
  if(len_a>1) {                                                                                    \
    if(len_b>1) {                                                                                  \
      IIF_LOOP(pa[i], pb[i], x)                                                                    \
    } else {                                                                                       \
      IIF_LOOP(pa[i], pb[0], x)                                                                    \
    }                                                                                              \
  } else {                                                                                         \
    if(len_b>1) {                                                                                  \
      IIF_LOOP(pa[0], pb[i], x)                                                                    \
    } else {                                                                                       \
      IIF_LOOP(pa[0], pb[0], x)                                                                    \
    }                                                                                              \
  }                                                                                                \

SEXP iifR(SEXP l, SEXP a, SEXP b, SEXP na, SEXP tprom, SEXP nthreads) {
  if (!isLogical(l)) {
    error("Argument 'test' must be logical.");
  }
  if (isS4(a) || isS4(b)) {
    error("S4 class objects are not supported.");
  }
  if (isNull(a)) error("Type NULL (argument 'yes') is not supported.");
  if (isNull(b)) error("Type NULL (argument 'no') is not supported.");
  if (!IS_BOOL(tprom)) {
    error("Argument 'tprom' must be either FALSE or TRUE and length 1.");
  }
  int nth = asInteger(nthreads);
  nth = nth > max_thread ? max_thread : (nth < min_thread ? min_thread : nth); //revisit this
  const R_xlen_t len_l  = xlength(l);
  const R_xlen_t len_a  = xlength(a);
  const R_xlen_t len_b  = xlength(b);
  const R_xlen_t len_na = xlength(na);
  SEXPTYPE ta = UTYPEOF(a);
  SEXPTYPE tb = UTYPEOF(b);
  SEXPTYPE tn = UTYPEOF(na);
  const bool na_non_null = !isNull(na);
  const bool tp = LOGICAL(tprom)[0] == 0;
  const bool fac_a = isFactor(a);
  const bool fac_b = isFactor(b);
  const bool fac_na = na_non_null && isFactor(na);
  int nprotect = 0;
  if (ta != tb) {
    if (tp) {
      error("'yes' is of type %s but 'no' is of type %s. Please make sure that both arguments have the same type.", type2char(ta), type2char(tb));
    } else {
      if(IS_VALID_TYPE(ta) && IS_VALID_TYPE(tb)) {
        if (!tp && ((ta < tb && fac_b && !fac_a) ||
                    (ta > tb && fac_a && !fac_b))) {
          error("'yes' and 'no' must both be factors or both not be factors when tprom = TRUE.");
        }
        if(ta < tb) {
          SEXP tmp = PROTECT(coerceVector(a, tb)); nprotect++;
          setAttrib(tmp, R_ClassSymbol, R_NilValue);
          setAttrib(tmp, R_LevelsSymbol, R_NilValue);
          a = tmp;
          ta = tb;
          copyMostAttrib(b, a);
        } else {
          SEXP tmp = PROTECT(coerceVector(b, ta)); nprotect++;
          setAttrib(tmp, R_ClassSymbol, R_NilValue);
          setAttrib(tmp, R_LevelsSymbol, R_NilValue);
          b = tmp;
          tb = ta;
          copyMostAttrib(a, b);
        }
      } else {
        if (!IS_VALID_TYPE(ta)) {
          error("Type %s (argument 'yes') is not supported.", type2char(ta));
        } else {
          error("Type %s (argument 'no') is not supported.", type2char(tb));
        }
      }
    }
  }
  if (len_a!=1 && len_a!=len_l) {
    error("Length of 'yes' is %zu but must be 1 or length of 'test' (%zu).", len_a, len_l);
  }
  if (len_b!=1 && len_b!=len_l) {
    error("Length of 'no' is %zu but must be 1 or length of 'test' (%zu).", len_b, len_l);
  }
  SEXP class_a = PROTECT(getAttrib(a, R_ClassSymbol)); nprotect++;
  SEXP class_b = PROTECT(getAttrib(b, R_ClassSymbol)); nprotect++;
  const bool classes_differ = !R_compute_identical(class_a, class_b, 0);
  if (tp) {
    if (classes_differ) {
      error("'yes' has different class than 'no'. Please make sure that both arguments have the same class."); 
    }
  } else if (classes_differ) {
    if (!tp && (fac_a != fac_b)) {
      error("'yes' and 'no' must both be factors or both not be factors when tprom = TRUE.");
    }
    SEXP b2 = PROTECT(duplicate(b)); nprotect++;
    copyMostAttrib(a, b2);
    b = b2;
  }
  if (na_non_null) {
    if (len_na!=1 && len_na!=len_l) {
      error("Length of 'na' is %zu but must be 1 or length of 'test' (%zu).", len_na, len_l);
    }
    if (tn != ta) {
      if (tp) {
        error("'yes' is of type %s but 'na' is of type %s. Please make sure that both arguments have the same type.", type2char(ta), type2char(tn));
      } else if (tn > ta) {
        error("Type of 'na' (%s) is higher than %s (highest type of 'yes' and 'no'). Please make sure that it is at lower or the same.", type2char(tn), type2char(ta));  
      } else {
        SEXP tmp = PROTECT(coerceVector(na, ta)); nprotect++;
        setAttrib(tmp, R_ClassSymbol, R_NilValue);
        setAttrib(tmp, R_LevelsSymbol, R_NilValue);
        na = tmp;
        tn = ta;
        copyMostAttrib(a, na);
      }
    }
    SEXP class_na = PROTECT(getAttrib(na, R_ClassSymbol)); nprotect++;
    if (tp) {
      if (!R_compute_identical(class_a, class_na, 0)) {
        error("'yes' has different class than 'na'. Please make sure that both arguments have the same class.");  
      }
    } else if (!R_compute_identical(class_a, class_na, 0)) {
      SEXP na2 = PROTECT(duplicate(na)); nprotect++;
      copyMostAttrib(a, na2);
      na = na2;
    }
  }
  if (isFactor(a)) {
    SEXP level_a = PROTECT(getAttrib(a, R_LevelsSymbol)); nprotect++;
    SEXP level_b = PROTECT(getAttrib(b, R_LevelsSymbol)); nprotect++;
    if (!R_compute_identical(level_a, level_b, 0)) {
      error("'yes' and 'no' are both type factor but their levels are different.");
    }
    if (na_non_null) {
      SEXP level_na = PROTECT(getAttrib(na, R_LevelsSymbol)); nprotect++;
      if (!R_compute_identical(level_a, level_na, 0)) {
        error("'yes' and 'na' are both type factor but their levels are different.");
      }
      if (!fac_na) {
        const R_xlen_t nlev = XLENGTH(level_a);
        const int *restrict pna = INTEGER(na);
        for (R_xlen_t j = 0; j < XLENGTH(na); ++j) {
          const int code = pna[j];
          if (code != NA_INTEGER && (code < 1 || code > nlev)) {
            error("'na' has factor codes outside the levels of 'yes'.");
          }
        }
      }
    }
  }
  const int *restrict pl = LOGICAL(l);
  SEXP ans = PROTECT(allocVector(ta, len_l)); nprotect++;
  copyMostAttrib(a, ans);
  switch(ta) {
  case LGLSXP: {
    int *restrict pans = LOGICAL(ans);
    const int *restrict pa = LOGICAL(a);
    const int *restrict pb = LOGICAL(b);
    if(na_non_null) {
      const int *restrict pna = LOGICAL(na);
      IIF_LOGIC(NA_LOGICAL)
    }
  } break;
  case INTSXP: {
    int *restrict pans = INTEGER(ans);
    const int *restrict pa = INTEGER(a);
    const int *restrict pb = INTEGER(b);
    if(na_non_null) {
      const int *restrict pna = INTEGER(na);
      IIF_LOGIC(NA_INTEGER)
    }
  } break;
  case REALSXP: {
    double *restrict pans = REAL(ans);
    const double *restrict pa = REAL(a);
    const double *restrict pb = REAL(b);
    if(na_non_null) {
      const double *restrict pna = REAL(na);
      IIF_LOGIC(NA_REAL)
    }
  } break;
  case CPLXSXP : {
    Rcomplex *restrict pans = COMPLEX(ans);
    const Rcomplex *restrict pa = COMPLEX(a);
    const Rcomplex *restrict pb = COMPLEX(b);
    Rcomplex NA_CPLX; NA_CPLX.r = NA_REAL; NA_CPLX.i = NA_REAL; // deal with that across all functions
    if(na_non_null) {
      const Rcomplex *restrict pna = COMPLEX(na);
      IIF_LOGIC(NA_CPLX)
    }
  } break;
  case STRSXP : {
    const ssize_t amask = len_a>1 ? SSIZE_MAX : 0;
    const ssize_t bmask = len_b>1 ? SSIZE_MAX : 0;
    const ssize_t namask = len_na>1 ? SSIZE_MAX : 0;
    const SEXP *restrict pa = STRING_PTR_RO(a);
    const SEXP *restrict pb = STRING_PTR_RO(b);
    const SEXP *restrict pna = na_non_null ? STRING_PTR_RO(na) : NULL;
    for (ssize_t i=0; i<len_l; ++i) {
      SET_STRING_ELT(ans, i, pl[i] == 1 ? pa[i & amask] : (pl[i] == 0 ? pb[i & bmask] :(na_non_null ? pna[i & namask] : NA_STRING)));
    }
  } break;
  case VECSXP : {
    const ssize_t amask = len_a>1 ? SSIZE_MAX : 0;
    const ssize_t bmask = len_b>1 ? SSIZE_MAX : 0;
    const ssize_t namask = len_na>1 ? SSIZE_MAX : 0;
    const SEXP *restrict pa  = SEXPPTR_RO(a);
    const SEXP *restrict pb  = SEXPPTR_RO(b);
    const SEXP *restrict pna = na_non_null ? SEXPPTR_RO(na) : NULL;
    for (ssize_t i=0; i<len_l; ++i) {
      if (pl[i]==NA_LOGICAL) {
        if (na_non_null) {
          SET_VECTOR_ELT(ans, i, pna[i & namask]);
        }
        continue;
      }
      SET_VECTOR_ELT(ans, i, pl[i]==0 ? pb[i & bmask] : pa[i & amask]);
    }
  } break;
  default:
    error("Type %s is not supported.", type2char(ta));
  }
  SEXP l_names = PROTECT(getAttrib(l, R_NamesSymbol)); nprotect++;
  if (!isNull(l_names)) {
    setAttrib(ans, R_NamesSymbol, l_names);
  }
  if (getAttrib(l, R_DimSymbol) != R_NilValue) {
    kit_copy_names_dim(l, ans);
  } else if (getAttrib(a, R_DimSymbol) != R_NilValue) {
    kit_copy_names_dim(a, ans);
  }
  UNPROTECT(nprotect);
  return ans;
}

static void nifFillDefault(SEXP ans, const SEXPTYPE type0, SEXP na,
                           const bool nonna, const R_xlen_t *p,
                           const R_xlen_t l, const ssize_t bmask) {
  switch (type0) {
  case LGLSXP: {
    int *restrict pans = LOGICAL(ans);
    const int *restrict pna = nonna ? LOGICAL(na) : NULL;
    for (R_xlen_t j = 0; j < l; ++j)
      pans[p[j]] = nonna ? pna[p[j] & bmask] : NA_LOGICAL;
  } break;
  case INTSXP: {
    int *restrict pans = INTEGER(ans);
    const int *restrict pna = nonna ? INTEGER(na) : NULL;
    for (R_xlen_t j = 0; j < l; ++j)
      pans[p[j]] = nonna ? pna[p[j] & bmask] : NA_INTEGER;
  } break;
  case REALSXP: {
    double *restrict pans = REAL(ans);
    const double *restrict pna = nonna ? REAL(na) : NULL;
    for (R_xlen_t j = 0; j < l; ++j)
      pans[p[j]] = nonna ? pna[p[j] & bmask] : NA_REAL;
  } break;
  case CPLXSXP: {
    Rcomplex *restrict pans = COMPLEX(ans);
    const Rcomplex *restrict pna = nonna ? COMPLEX(na) : NULL;
    Rcomplex na_cplx; na_cplx.r = NA_REAL; na_cplx.i = NA_REAL;
    for (R_xlen_t j = 0; j < l; ++j)
      pans[p[j]] = nonna ? pna[p[j] & bmask] : na_cplx;
  } break;
  case STRSXP: {
    const SEXP *restrict pna = nonna ? STRING_PTR_RO(na) : NULL;
    for (R_xlen_t j = 0; j < l; ++j)
      SET_STRING_ELT(ans, p[j], nonna ? pna[p[j] & bmask] : NA_STRING);
  } break;
  case VECSXP: {
    if (nonna) {
      const SEXP *restrict pna = SEXPPTR_RO(na);
      for (R_xlen_t j = 0; j < l; ++j)
        SET_VECTOR_ELT(ans, p[j], pna[p[j] & bmask]);
    }
  } break;
  default:
    error("Type %s is not supported.", type2char(type0));
  }
}

static bool nifSameAttrib(SEXP a, SEXP b, SEXP sym) {
  SEXP aa = PROTECT(getAttrib(a, sym));
  SEXP bb = PROTECT(getAttrib(b, sym));
  const bool same = R_compute_identical(aa, bb, 0);
  UNPROTECT(2);
  return same;
}

static bool nifValidateDefault(SEXP def, SEXP canon, R_xlen_t len0,
                               SEXPTYPE type0, bool ifact) {
  if (isNull(def)) return false;
  const R_xlen_t len_na = xlength(def);
  if (len_na != 1 && len_na != len0) {
    error("Length of 'default' must either be 1 or length of logical condition.");
  }
  const SEXPTYPE tn = UTYPEOF(def);
  if (tn != type0) {
    error("Resulting value is of type %s but 'default' is of type %s. "
          "Please make sure that both arguments have the same type.",
          type2char(type0), type2char(tn));
  }
  if (!nifSameAttrib(canon, def, R_ClassSymbol)) {
    error("Resulting value has different class than 'default'. "
          "Please make sure that both arguments have the same class.");
  }
  if (ifact && !nifSameAttrib(canon, def, R_LevelsSymbol)) {
    error("Resulting value and 'default' are both type factor but their levels are different.");
  }
  return true;
}

static SEXP nifCore(SEXP na_eager, SEXP na_expr, SEXP rho, SEXP args,
                    const bool lazy_default) {
  const R_len_t nargs = length(args);
  if (nargs % 2) {
    error("Received %d inputs; please supply an even number of arguments in ... "
            "consisting of logical condition, resulting value pairs (in that order). "
            "Note that argument 'default' must be named explicitly (e.g.: default=0)", nargs);
  }
  if (nargs == 0) {
    error("Argument '...' must contain at least one value/output pair.");
  }
  SEXP cons = R_NilValue, outs = R_NilValue, canon = R_NilValue;
  SEXP ans = R_NilValue, def = R_NilValue;
  PROTECT_INDEX Icons, Iouts, Icanon, Ians, Idef;
  PROTECT_WITH_INDEX(cons, &Icons);
  PROTECT_WITH_INDEX(outs, &Iouts);
  PROTECT_WITH_INDEX(canon, &Icanon);
  PROTECT_WITH_INDEX(ans, &Ians);
  PROTECT_WITH_INDEX(def, &Idef);
  bool def_loaded = !lazy_default;
  if (!lazy_default) REPROTECT(def = na_eager, Idef);

  REPROTECT(cons = eval(PTR_ETL(args, 0), rho), Icons);
  if (!isLogical(cons)) {
    error("Argument #1 must be logical.");
  }
  const R_xlen_t len0 = xlength(cons);
  R_xlen_t *restrict p = (R_xlen_t*) R_alloc((size_t) len0, sizeof(R_xlen_t));
  for (R_xlen_t j = 0; j < len0; ++j) p[j] = j;
  R_xlen_t len2 = len0;
  const int npairs = nargs / 2;
  const int dn = npairs - 1;
  SEXPTYPE type0 = NILSXP;
  bool ifact = false;
  bool have_type = false;
  int canon_arg = 0;

  #define NIF_LOAD_DEFAULT() do { \
    if (!def_loaded) { \
      if (lazy_default && na_expr == R_NilValue) { \
        REPROTECT(def = R_NilValue, Idef); \
      } else { \
        REPROTECT(def = eval(lazy_default ? na_expr : R_NilValue, rho), Idef); \
      } \
      def_loaded = true; \
    } \
  } while (0)

  #define NIF_ADOPT_CANON(value, argnum) do { \
    REPROTECT(canon = (value), Icanon); \
    canon_arg = (argnum); \
    REPROTECT(ans = allocVector(UTYPEOF(canon), len0), Ians); \
    type0 = UTYPEOF(canon); \
    ifact = isFactor(canon); \
    copyMostAttrib(canon, ans); \
    if (XLENGTH(canon) == len0) kit_copy_names_dim(canon, ans); \
    have_type = true; \
  } while (0)

  for (int i = 0; i < npairs; ++i) {
    if (i > 0) {
      REPROTECT(cons = eval(PTR_ETL(args, 2*i), rho), Icons);
      if (!isLogical(cons)) {
        error("Argument #%d must be logical.", 2*i+1);
      }
    }
    if (xlength(cons) != len0) {
      error("Argument #%d has a different length than argument #1. "
              "Please make sure all logical conditions have the same length.",
              i*2+1);
    }
    const int *restrict pcons = LOGICAL(cons);
    bool any = false;
    for (R_xlen_t j = 0; j < len2; ++j) {
      if (pcons[p[j]] == 1) { any = true; break; }
    }
    if (!any) {
      if (i == dn) {
        NIF_LOAD_DEFAULT();
        if (!have_type) {
          if (!isNull(def)) {
            if (isS4(def)) {
              error("S4 class objects are not supported.");
            }
            const R_xlen_t len_def = xlength(def);
            if (len_def != 1 && len_def != len0) {
              error("Length of 'default' must either be 1 or length of logical condition.");
            }
            NIF_ADOPT_CANON(def, 2*i+2);
            const ssize_t bmask = len_def > 1 ? SSIZE_MAX : 0;
            nifFillDefault(ans, type0, def, true, p, len2, bmask);
          } else {
            REPROTECT(outs = eval(PTR_ETL(args, 1), rho), Iouts);
            if (isS4(outs)) {
              error("S4 class objects are not supported.");
            }
            if (isNull(outs)) {
              error("Type NULL is not supported for output values.");
            }
            const R_xlen_t len1 = xlength(outs);
            if (len1 != len0 && len1 != 1) {
              error("Length of output value #%d must either be 1 or length of logical condition.", 2);
            }
            NIF_ADOPT_CANON(outs, 0);
            nifFillDefault(ans, type0, R_NilValue, false, p, len2, 0);
          }
        } else {
          const bool nonna = nifValidateDefault(def, canon, len0, type0, ifact);
          const ssize_t bmask = nonna && xlength(def) > 1 ? SSIZE_MAX : 0;
          nifFillDefault(ans, type0, nonna ? def : R_NilValue, nonna, p, len2, bmask);
        }
        break;
      }
      continue;
    }
    REPROTECT(outs = eval(PTR_ETL(args, 2*i+1), rho), Iouts);
    if (isS4(outs)) {
      error("S4 class objects are not supported.");
    }
    if (isNull(outs)) {
      error("Type NULL is not supported for output values.");
    }
    const R_xlen_t len1 = xlength(outs);
    if (!have_type) {
      if (len1 != len0 && len1 != 1) {
        error("Length of output value #%d must either be 1 or length of logical condition.", i*2+2);
      }
      NIF_ADOPT_CANON(outs, i);
    } else {
      const SEXPTYPE type1 = UTYPEOF(outs);
      if (type1 != type0) {
        error("Argument #%d is of type %s, however argument #%d is of type %s. "
                "Please make sure all output values have the same type.",
                i*2+2, type2char(type1), canon_arg*2+2, type2char(type0));
      }
      if (!nifSameAttrib(outs, canon, R_ClassSymbol)) {
        error("Argument #%d has different class than argument #%d, "
                "Please make sure all output values have the same class.",
                i*2+2, canon_arg*2+2);
      }
      if (ifact && !nifSameAttrib(outs, canon, R_LevelsSymbol)) {
        error("Argument #%d and argument #%d are both factor but their levels are different.",
                canon_arg*2+2, i*2+2);
      }
      if (len1 != len0 && len1 != 1) {
        error("Length of output value #%d must either be 1 or length of logical condition.", i*2+2);
      }
    }
    const ssize_t amask = len1 > 1 ? SSIZE_MAX : 0;
    R_xlen_t l = 0;
    switch(type0) {
    case LGLSXP: {
      const int *restrict pouts = LOGICAL(outs);
      int *restrict pans = LOGICAL(ans);
      if (i == 0) {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[j] == 1) {
            pans[j] = pouts[j & amask];
          } else {
            p[l++] = j;
          }
        }
      } else {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[p[j]] == 1) {
            pans[p[j]] = pouts[p[j] & amask];
          } else {
            p[l++] = p[j];
          }
        }
      }
    } break;
    case INTSXP: {
      const int *restrict pouts = INTEGER(outs);
      int *restrict pans = INTEGER(ans);
      if (i == 0) {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[j] == 1) {
            pans[j] = pouts[j & amask];
          } else {
            p[l++] = j;
          }
        }
      } else {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[p[j]] == 1) {
            pans[p[j]] = pouts[p[j] & amask];
          } else {
            p[l++] = p[j];
          }
        }
      }
    } break;
    case REALSXP: {
      const double *restrict pouts = REAL(outs);
      double *restrict pans = REAL(ans);
      if (i == 0) {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[j] == 1) {
            pans[j] = pouts[j & amask];
          } else {
            p[l++] = j;
          }
        }
      } else {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[p[j]] == 1) {
            pans[p[j]] = pouts[p[j] & amask];
          } else {
            p[l++] = p[j];
          }
        }
      }
    } break;
    case CPLXSXP: {
      const Rcomplex *restrict pouts = COMPLEX(outs);
      Rcomplex *restrict pans = COMPLEX(ans);
      if (i == 0) {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[j] == 1) {
            pans[j] = pouts[j & amask];
          } else {
            p[l++] = j;
          }
        }
      } else {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[p[j]] == 1) {
            pans[p[j]] = pouts[p[j] & amask];
          } else {
            p[l++] = p[j];
          }
        }
      }
    } break;
    case STRSXP: {
      const SEXP *restrict pouts = STRING_PTR_RO(outs);
      if (i == 0) {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[j] == 1) {
            SET_STRING_ELT(ans, j, pouts[j & amask]);
          } else {
            p[l++] = j;
          }
        }
      } else {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[p[j]] == 1) {
            SET_STRING_ELT(ans, p[j], pouts[p[j] & amask]);
          } else {
            p[l++] = p[j];
          }
        }
      }
    } break;
    case VECSXP: {
      const SEXP *restrict pouts = SEXPPTR_RO(outs);
      if (i == 0) {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[j] == 1) {
            SET_VECTOR_ELT(ans, j, pouts[j & amask]);
          } else {
            p[l++] = j;
          }
        }
      } else {
        for (ssize_t j = 0; j < len2; ++j) {
          if (pcons[p[j]] == 1) {
            SET_VECTOR_ELT(ans, p[j], pouts[p[j] & amask]);
          } else {
            p[l++] = p[j];
          }
        }
      }
    } break;
    default:
      error("Type %s is not supported.", type2char(type0));
    }
    if (l == 0) {
      break;
    }
    if (i == dn) {
      NIF_LOAD_DEFAULT();
      const bool nonna = nifValidateDefault(def, canon, len0, type0, ifact);
      const ssize_t bmask = nonna && xlength(def) > 1 ? SSIZE_MAX : 0;
      nifFillDefault(ans, type0, nonna ? def : R_NilValue, nonna, p, l, bmask);
      break;
    }
    len2 = l;
  }
  #undef NIF_LOAD_DEFAULT
  #undef NIF_ADOPT_CANON
  UNPROTECT(5);
  return ans;
}

SEXP nifR(SEXP na, SEXP rho, SEXP args) {
  return nifCore(na, R_NilValue, rho, args, false);
}

SEXP nifLazyR(SEXP na_expr, SEXP rho, SEXP args) {
  return nifCore(R_NilValue, na_expr, rho, args, true);
}
