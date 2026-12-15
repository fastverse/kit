# Function calls

kit_ascii = function(x) isTRUE(.Call(CkitStrsAsciiR, x))
kit_pair_mixed = function(a, b) isTRUE(.Call(CkitPairMixedEncR, a, b))

# TRUE when one character vector, factor, matrix or data frame contains the
# same text under more than one declared encoding. The check runs in C so the
# common all-one-encoding path does not allocate an Encoding() vector.
kit_needs_utf8 = function(x) {
  if (is.character(x)) return(isTRUE(.Call(CkitMixedEncR, x)))
  if (is.factor(x)) return(isTRUE(.Call(CkitMixedEncR, levels(x))))
  if (is.data.frame(x)) return(any(vapply(x, kit_needs_utf8, logical(1))))
  FALSE
}

# Convert only mixed-encoding character data to UTF-8, leaving all other input
# unchanged. This keeps base R's equality rules without changing the fast path.
kit_utf8 = function(x) {
  if (is.character(x)) return(if (kit_needs_utf8(x)) enc2utf8(x) else x)
  if (is.factor(x)) {
    lev = levels(x)
    if (isTRUE(.Call(CkitMixedEncR, lev))) levels(x) = enc2utf8(lev)
    return(x)
  }
  if (is.data.frame(x)) {
    for (j in seq_along(x)) {
      col = x[[j]]
      if ((is.character(col) || is.factor(col)) && kit_needs_utf8(col)) {
        x[[j]] = kit_utf8(col)
      }
    }
    return(x)
  }
  x
}

charToFact  = function(x, decreasing=FALSE, addNA=TRUE, nThread=getOption("kit.nThread"), checkEnc=FALSE) .Call(CcharToFactR, if (checkEnc) kit_utf8(x) else x, decreasing, nThread, NA, NULL, addNA)
clearData   = function(x, verbose=FALSE) .Call(CclearMappingObjectR, x, checkVerbose(verbose))
count       = function(x, value) {
  if (is.character(x) && is.character(value) &&
      !kit_ascii(value) && kit_pair_mixed(x, value)) {
    x = enc2utf8(x)
    value = enc2utf8(value)
  }
  .Call(CcountR, x, value)
}
countNA     = function(x) .Call(CcountNAR, x)
countOccur  = function(x, checkEnc=FALSE) .Call(CcountOccurR, if (checkEnc) kit_utf8(x) else x)
fduplicated = function(x, fromLast = FALSE, checkEnc=FALSE) .Call(CdupR, if (checkEnc) kit_utf8(x) else x, FALSE, fromLast)
fpos        = function(needle, haystack, all=TRUE, overlap=TRUE) {
  if (is.character(needle) && is.character(haystack) &&
      !kit_ascii(needle) && kit_pair_mixed(needle, haystack)) {
    needle = enc2utf8(needle)
    haystack = enc2utf8(haystack)
  }
  .Call(CfposR, needle, haystack, all, overlap)
}
funique     = function(x, fromLast = FALSE, checkEnc=FALSE) .Call(CdupR, if (checkEnc) kit_utf8(x) else x, TRUE, fromLast)
iif         = function(test, yes, no, na=NULL, tprom=FALSE, nThread=getOption("kit.nThread")) .Call(CiifR, test, yes, no, na, tprom, nThread)
nif         = function(..., default=NULL) .Call(CnifLazyR, substitute(default), parent.frame(), as.list(substitute(...())))
nswitch     = function(x, ..., default=NULL, nThread=getOption("kit.nThread"), checkEnc = TRUE) .Call(CnswitchR, x, default, nThread, checkEnc, list(...))
pall        = function(..., na.rm=FALSE) .Call(CpallR, na.rm, if (...length() == 1L && is.list(..1)) ..1 else list(...))
pallNA      = function(...) { x = if (...length() == 1L && is.list(..1)) unclass(..1) else list(...); .Call(CpcountNAR, x) == length(x) }
pallv       = function(..., value) { x = if (...length() == 1L && is.list(..1)) unclass(..1) else list(...); pcount(..., value = value) == length(x) }                                                                     
pany        = function(..., na.rm=FALSE) .Call(CpanyR, na.rm, if (...length() == 1L && is.list(..1)) ..1 else list(...))
panyNA      = function(...) as.logical(pcountNA(...))
panyv       = function(..., value) as.logical(pcount(..., value = value))
pcountNA    = function(...) .Call(CpcountNAR, if (...length() == 1L && is.list(..1)) ..1 else list(...))
pfirst      = function(...) .Call(CpfirstR, FALSE, if (...length() == 1L && is.list(..1)) ..1 else list(...))
plast       = function(...) .Call(CpfirstR, TRUE, if (...length() == 1L && is.list(..1)) ..1 else list(...))
fpmin       = function(..., na.rm=FALSE) .Call(CfpminR, na.rm, if (...length() == 1L && is.list(..1)) ..1 else list(...))
fpmax       = function(..., na.rm=FALSE) .Call(CfpmaxR, na.rm, if (...length() == 1L && is.list(..1)) ..1 else list(...))
pmean       = function(..., na.rm=FALSE) .Call(CpmeanR, na.rm, if (...length() == 1L && is.list(..1)) ..1 else list(...))
pprod       = function(..., na.rm=FALSE) .Call(CpprodR, na.rm, if (...length() == 1L && is.list(..1)) ..1 else list(...))
prange      = function(..., na.rm=FALSE) .Call(CprangeR, na.rm, if (...length() == 1L && is.list(..1)) ..1 else list(...))
psum        = function(..., na.rm=FALSE) .Call(CpsumR,  na.rm, if (...length() == 1L && is.list(..1)) ..1 else list(...))
setlevels   = function(x, old = levels(x), new, skip_absent=FALSE) invisible(.Call(CsetlevelsR, x, old, new, skip_absent))
topn        = function(vec, n=6L, decreasing=TRUE, hasna=TRUE,index=TRUE) if(index) .Call(CtopnR, vec, n, decreasing, hasna, NULL) else vec[.Call(CtopnR, vec, n, decreasing, hasna, NULL)]
uniqLen     = function(x, checkEnc=FALSE) .Call(CdupLenR, if (checkEnc) kit_utf8(x) else x)
vswitch     = function(x, values, outputs, default=NULL, nThread=getOption("kit.nThread"), checkEnc = TRUE) .Call(CvswitchR, x, values, outputs, default, nThread, checkEnc)

.onUnload   = function(libpath) library.dynam.unload("kit", libpath) #nocov

.onAttach   = function(libname, pkgname) { #nocov
  omp = if(.Call(CompEnabledR)) "enabled" else "disabled" #nocov
  nth = getOption("kit.nThread", 1L) #nocov
  if (is.null(nth) || length(nth) != 1L || is.na(nth)) nth = 1L #nocov
  thd = if (nth > 1L) " threads)" else " thread)" #nocov
  if (interactive()) packageStartupMessage(paste0("Attaching kit ", packageVersion("kit"), " (OPENMP ",omp," using ",nth,thd)) #nocov
} #nocov

.onLoad     = function(libname, pkgname) { #nocov
  if (is.null(getOption("kit.nThread"))) { #nocov
    options("kit.nThread"=1L) #nocov
  } #nocov
} #nocov

pcount      = function(..., value) {
  if (missing(value) || is.null(value) || length(value) != 1L) {
    stop("Argument 'value' must be non NULL and length 1.")
  }
  x = if (...length() == 1L && is.list(..1)) ..1 else list(...)
  if (is.character(value) && !is.na(value) && !kit_ascii(value)) {
    mixed = FALSE
    for (a in x) {
      if (is.character(a) && kit_pair_mixed(value, a)) {
        mixed = TRUE
        break
      }
    }
    if (mixed) {
      value = enc2utf8(value)
      x = lapply(x, function(a) if (is.character(a)) enc2utf8(a) else a)
    }
  }
  if (isTRUE(is.na(value))) {
    .Call(CpcountNAR, x)
  } else {
    .Call(CpcountR, value, x)
  }
}

psort = function(x, decreasing = FALSE, na.last = NA, nThread=getOption("kit.nThread"), c.locale = TRUE) {
  if (typeof(x) == "character") {
    return(.Call(CcpsortR, x, decreasing, nThread, na.last, NULL, FALSE, c.locale))
  }
  warning("Function 'psort' was only implemented for character vectors. Defaulting to base::sort.")
  sort(x, decreasing = decreasing, na.last = na.last,
       method = if (c.locale && !is.complex(x)) "radix" else "quick")
}

shmName = function(map_name) {
  if (!is.character(map_name) || length(map_name) != 1L || is.na(map_name) || !nzchar(map_name)) {
    stop("Argument 'map_name' must be a single non-empty, non-missing string.")
  }
  map_name = sub("^/*", "/", map_name)
  # the length object of "x" is "x_key", so such a name would overwrite another mapping (#139)
  if (endsWith(map_name, "_key")) {
    stop("Argument 'map_name' must not end with '_key' because kit appends '_key' to the shared-memory name.")
  }
  # 27 = leading slash + 26 name bytes; macOS allows 31 bytes once "_key" is appended
  if (grepl("darwin", R.version$platform, ignore.case = TRUE) &&
      nchar(map_name, type = "bytes") > 27L) {
    stop("On macOS, 'map_name' must be at most 26 characters because kit appends '_key' to the shared-memory name.")
  }
  map_name
}

checkVerbose = function(verbose) {
  if (!is.logical(verbose) || length(verbose) != 1L || is.na(verbose)) {
    stop("Argument 'verbose' must be TRUE or FALSE and length 1.")
  }
  verbose
}

shareData = function(data, map_name, verbose=FALSE) {
  map_name = shmName(map_name)
  verbose = checkVerbose(verbose)
  # raw serialization skips the extra full-payload connection copy (#74)
  .Call(
    CcreateMappingObjectR, map_name, paste0(map_name,"_key"),
    serialize(data, NULL), verbose
  )
}

getData = function(map_name, verbose=FALSE) {
  map_name = shmName(map_name)
  verbose = checkVerbose(verbose)
  unserialize(.Call(CgetMappingObjectR, map_name, paste0(map_name,"_key"), verbose))
}
