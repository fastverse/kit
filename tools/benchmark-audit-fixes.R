# Benchmarks for the audit-findings fixes. Manual only, not run in CI.
# Usage: Rscript tools/benchmark-audit-fixes.R [library] [label]
# Compare labels with e.g. diff <(grep baseline) <(grep fixed) after sorting.
args <- commandArgs(trailingOnly = TRUE)
if (length(args) > 2L) stop("Usage: Rscript tools/benchmark-audit-fixes.R [library] [label]")
if (length(args) >= 1L && nzchar(args[[1]])) .libPaths(c(args[[1]], .libPaths()))
label <- if (length(args) >= 2L) args[[2]] else "current"
library(kit)
options(kit.nThread = 1L)

bench <- function(f, reps = 7L, calls = 3L) {
  invisible(f())
  times <- numeric(reps)
  for (i in seq_len(reps)) {
    invisible(gc())
    start <- proc.time()[["elapsed"]]
    for (j in seq_len(calls)) f()
    times[[i]] <- (proc.time()[["elapsed"]] - start) / calls
  }
  out <- median(times)
  cat(sprintf("%s\t%.4f\n", label, out))
  invisible(out)
}
run <- function(name, f, ...) {
  cat(sprintf("# %s ", name))
  bench(f, ...)
}

set.seed(42)
n <- 10000000L
xi  <- sample.int(1000000L, n, TRUE)
xd  <- rnorm(n)
xs  <- sample(sprintf("s%d", 1:1000), n, TRUE)
lgi <- sample(c(TRUE, FALSE, NA), n, TRUE)
fct <- factor(sample.int(100L, n, TRUE))
dfi <- data.frame(a = xi[1:2000000], b = sample.int(100L, 2000000L, TRUE), c = xs[1:2000000])
mi  <- matrix(xi[1:2000000], 200000L, 10L)
ti  <- sample(c(TRUE, FALSE, NA), n, TRUE)

run("funique_int",      function() funique(xi))
run("funique_chr",      function() funique(xs))
run("funique_factor",   function() funique(fct))
run("funique_logical",  function() funique(lgi))
run("uniqLen_chr",      function() uniqLen(xs))
run("funique_df_mixed", function() funique(dfi))
run("funique_matrix",   function() funique(mi))
run("psum_int",         function() psum(xi, xi))
run("psum_dbl",         function() psum(xd, xd))
run("pmean_dbl",        function() pmean(xd, xd, na.rm = TRUE))
run("fpmin_dbl",        function() fpmin(xd, xd))
run("fpmax_dbl_narm",   function() fpmax(xd, xd, na.rm = TRUE))
run("iif_int",          function() iif(ti, xi, xi))
run("iif_chr",          function() iif(ti, xs, xs))
run("nif_first_pair",   function() nif(xi > 500000L, xi, xi < 500000L, xi, default = 0L))
run("vswitch_le8",      function() vswitch(xi, 1:5, letters[1:5], default = "z"))
run("nswitch_le8",      function() nswitch(xi, 1L, "a", 2L, "b", 3L, "c", default = "z"))
run("vswitch_hash",     function() vswitch(xi, 1:100, sprintf("o%d", 1:100), default = "z"))
run("topn_random_n6",   function() topn(xi, 6L))
run("topn_random_n1500",function() topn(xi, 1500L))
# adversarial: ascending input, decreasing topn replaces on every element
run("topn_reverse",     function() topn(sort.int(xi[1:2000000L]), 1500L), reps = 3L, calls = 1L)
run("psort_chr_1m",     function() psort(xs[1:1000000L]), reps = 3L, calls = 1L)
run("charToFact_1m",    function() charToFact(xs[1:1000000L]), reps = 3L, calls = 1L)
run("countOccur_chr",   function() countOccur(xs))
run("countOccur_factor",function() countOccur(fct))
run("countOccur_logical",function() countOccur(lgi))
run("count_chr",        function() count(xs, "s42"))
run("pcount_chr",       function() pcount(xs, xs, value = "s42"))
hay <- c(rep(2L, 9999999L), 1L)
run("fpos_first_only",  function() fpos(1L, hay, all = FALSE))
haym <- matrix(2L, 2000L, 2000L); haym[2000L, 2000L] <- 1L
run("fpos_matrix_first",function() fpos(matrix(1L, 2L, 2L), haym, all = FALSE))
run("fpos_vector_all",  function() fpos(c(2L, 2L), hay[1:1000000L]))
# shared memory round trip (POSIX one-shot read; re-share each rep)
big <- as.raw(numeric(1e7))
run("share_roundtrip_10mb", function() {
  nm <- paste0("/kitbench-", Sys.getpid())
  h <- shareData(big, nm)
  v <- getData(nm)
  clearData(h)
  v
}, reps = 3L, calls = 1L)
cat(sprintf("# done R=%s kit=%s\n", R.version.string, as.character(packageVersion("kit"))))
