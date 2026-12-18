# kit.nThread option robustness (.onLoad/.onAttach) — tinytest (see issue #56).
# Runs even with OpenMP disabled (unlike test-nthread.R): direct .onLoad/.onAttach
# calls, no detach/reattach so the suite session stays attached.

sys.source("helper-kit.R", envir = environment())

old_nthread <- getOption("kit.nThread", NULL)
has_old <- "kit.nThread" %in% names(options())
on.exit(if (has_old) options(kit.nThread = old_nthread) else options(kit.nThread = NULL), add = TRUE)

no_error <- function(expr) {
  !inherits(tryCatch({ expr; NULL }, error = function(e) e), "error")
}

# --- .onLoad restores default when missing, preserves existing ---
options(kit.nThread = NULL)
kit:::.onLoad(NULL, "kit")
expect_identical(getOption("kit.nThread"), 1L, info="nthnull-load-001")
options(kit.nThread = 2L)
kit:::.onLoad(NULL, "kit")
expect_identical(getOption("kit.nThread"), 2L, info="nthnull-load-002")

# --- .onAttach never errors on NULL/NA/0/"2"/length>1 (issue #56) ---
options(kit.nThread = NULL)
expect_true(no_error(kit:::.onAttach(NULL, "kit")), info="nthnull-attach-001")
options(kit.nThread = NA_integer_)
expect_true(no_error(kit:::.onAttach(NULL, "kit")), info="nthnull-attach-002")
options(kit.nThread = NA)
expect_true(no_error(kit:::.onAttach(NULL, "kit")), info="nthnull-attach-003")
options(kit.nThread = 0L)
expect_true(no_error(kit:::.onAttach(NULL, "kit")), info="nthnull-attach-004")
options(kit.nThread = "2")
expect_true(no_error(kit:::.onAttach(NULL, "kit")), info="nthnull-attach-005")
options(kit.nThread = c(1L, 2L))
expect_true(no_error(kit:::.onAttach(NULL, "kit")), info="nthnull-attach-006")

# --- functions honour NULL default without error ---
options(kit.nThread = NULL)
expect_identical(iif(c(TRUE, FALSE), 1L, 0L), c(1L, 0L), info="nthnull-iif-001")
expect_identical(vswitch(c("a", "b"), "a", 1L), c(1L, NA_integer_), info="nthnull-vswitch-001")

# --- numeric thread option is accepted by every threaded function (#9) ---
options(kit.nThread = 2)
expect_identical(psort(c("b", "a")), c("a", "b"), info="nthnum-psort-001")
expect_identical(levels(charToFact(c("b", "a"))), c("a", "b"), info="nthnum-charToFact-001")
options(kit.nThread = NULL)
expect_identical(psort(c("b", "a")), c("a", "b"), info="nthnum-psort-002")
expect_identical(levels(charToFact(c("b", "a"))), c("a", "b"), info="nthnum-charToFact-002")
# --- audit: every threaded function tolerates the same kit.nThread values ---
for (optval in list(NULL, NA_integer_, NA, 2, 2L, 0L, "2", c(1L, 2L))) {
  options(kit.nThread = optval)
  expect_identical(psort(c("b", "a")), c("a", "b"), info = "audit-nthread-psort-001")
  expect_identical(charToFact(c("b", "a")), factor(c("b", "a")), info = "audit-nthread-charToFact-001")
  expect_identical(iif(c(TRUE, FALSE), 1L, 0L), c(1L, 0L), info = "audit-nthread-iif-001")
}
options(kit.nThread = 2)
expect_identical(psort(c("b", "a")), c("a", "b"), info = "audit-nthread-double-001")
options(kit.nThread = old_nthread)
