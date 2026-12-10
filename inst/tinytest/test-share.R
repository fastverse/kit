# Tests for shareData() / getData() / clearData() — shared-memory data sharing
# tinytest version (see issue #54).
# Legacy IDs 0022.001-0022.002 preserved as info= labels.

share_or_skip <- function(data, name) {
  err <- NULL
  h <- tryCatch(shareData(data, name), error = function(e) { err <<- e; NULL })
  if (is.null(h)) {
    if (grepl("Creating file mapping|shm_open", conditionMessage(err))) {
      exit_file("shared memory unavailable - skipping shareData tests")
    }
    stop(err)
  }
  h
}

# --- R-side validation (issue #59): no shm needed, runs even without shm ---
expect_error(shareData(mtcars, ""), pattern = "Argument 'map_name' must be a single non-empty, non-missing string.", fixed = TRUE, info = "share-0059.001 empty map_name")
expect_error(shareData(mtcars, NA_character_), pattern = "Argument 'map_name' must be a single non-empty, non-missing string.", fixed = TRUE, info = "share-0059.002 NA map_name")
expect_error(shareData(mtcars, character(0)), pattern = "Argument 'map_name' must be a single non-empty, non-missing string.", fixed = TRUE, info = "share-0059.003 length-0 map_name")
expect_error(shareData(mtcars, 123), pattern = "Argument 'map_name' must be a single non-empty, non-missing string.", fixed = TRUE, info = "share-0059.004 non-character map_name")
expect_error(shareData(mtcars, "share59", verbose = NA), pattern = "Argument 'verbose' must be TRUE or FALSE and length 1.", fixed = TRUE, info = "share-0059.005 NA verbose")
expect_error(shareData(mtcars, "share59", verbose = "yes"), pattern = "Argument 'verbose' must be TRUE or FALSE and length 1.", fixed = TRUE, info = "share-0059.006 non-logical verbose")
expect_error(getData(""), pattern = "Argument 'map_name' must be a single non-empty, non-missing string.", fixed = TRUE, info = "share-0059.007 getData empty map_name")
expect_error(getData(NA_character_), pattern = "Argument 'map_name' must be a single non-empty, non-missing string.", fixed = TRUE, info = "share-0059.008 getData NA map_name")
expect_error(getData("share59", verbose = NA), pattern = "Argument 'verbose' must be TRUE or FALSE and length 1.", fixed = TRUE, info = "share-0059.009 getData NA verbose")
expect_error(shareData(mtcars, "foo_key"), pattern = "Argument 'map_name' must not end with '_key'", fixed = TRUE, info = "share-0139.001 shareData _key suffix")
expect_error(shareData(mtcars, "/foo_key"), pattern = "Argument 'map_name' must not end with '_key'", fixed = TRUE, info = "share-0139.002 shareData _key suffix with slash")
expect_error(getData("foo_key"), pattern = "Argument 'map_name' must not end with '_key'", fixed = TRUE, info = "share-0139.003 getData _key suffix")
if (grepl("darwin", R.version$platform, ignore.case = TRUE)) {
  long_name <- strrep("a", 27L)
  expect_error(shareData(1:3, long_name),
               pattern = "On macOS, 'map_name' must be at most 26 characters",
               fixed = TRUE, info = "share-0059.010 macOS name limit")
  expect_error(getData(long_name),
               pattern = "On macOS, 'map_name' must be at most 26 characters",
               fixed = TRUE, info = "share-0059.011 macOS name limit getData")
}
expect_error(clearData(1), pattern = "Argument 'x' must be an external pointer like the one returned by shareData().", fixed = TRUE, info = "share-0055.001 clearData invalid pointer")

map_name <- paste0("/kit55-", Sys.getpid())
x <- share_or_skip(mtcars, map_name)
invisible(gc())
expect_identical(getData(map_name), mtcars, info = "share-0022.001 getData roundtrip")
if (.Platform$OS.type == "windows") {
  expect_identical(getData(map_name), mtcars, info = "share-0055.002 Windows mapping remains readable")
} else {
  expect_error(getData(map_name), pattern = "Creating file mapping...ERROR", fixed = TRUE, info = "share-0055.002 getData consumes map")
}
expect_true(clearData(x), info = "share-0022.002 clearData")
expect_true(!clearData(x), info = "share-0055.003 clearData twice")

x <- shareData(1:10, map_name)
expect_identical(getData(map_name), 1:10, info = "share-0055.004 re-share after clear")
expect_true(clearData(x), info = "share-0055.005 re-share clearData")

if (grepl("darwin", R.version$platform, ignore.case = TRUE)) {
  # 26 bytes is the largest name that leaves room for "_key" under the 31-byte limit
  limit_name <- strrep("k", 26L)
  limit <- shareData(1:3, limit_name)
  expect_identical(getData(limit_name), 1:3, info = "share-0059.012 macOS 26-byte name")
  expect_true(clearData(limit), info = "share-0059.013 macOS 26-byte name cleanup")
  slash_name <- paste0("/", strrep("l", 26L))
  limit <- shareData(1:3, slash_name)
  expect_identical(getData(slash_name), 1:3, info = "share-0059.014 macOS long name with leading slash")
  expect_true(clearData(limit), info = "share-0059.015 macOS long name with leading slash cleanup")
}

size_name <- paste0("/kit55-size-", Sys.getpid())
small <- share_or_skip(1:3, size_name)
expect_error(shareData(as.list(seq_len(10000)), size_name), pattern = "ERROR", fixed = TRUE, info = "share-0055.006 undersized mapping reuse")
expect_true(clearData(small), info = "share-0055.007 undersized mapping cleanup")

owner_name <- paste0("/kit55-owner-", Sys.getpid())
first <- share_or_skip(1:3, owner_name)
second <- shareData(4:6, owner_name)
expect_true(clearData(second), info = "share-0055.008 non-owner cleanup")
expect_identical(getData(owner_name), 4:6, info = "share-0055.009 owner remains readable")
if (.Platform$OS.type != "windows") {
  replacement <- shareData(7:9, owner_name)
  expect_true(clearData(first), info = "share-0055.012 old owner cleanup")
  expect_identical(getData(owner_name), 7:9, info = "share-0055.013 replacement remains readable")
  expect_true(clearData(replacement), info = "share-0055.014 replacement cleanup")
} else {
  expect_true(clearData(first), info = "share-0055.010 owner cleanup")
}

# Re-sharing under a live name must transfer ownership: clearing the older
# pointer must not unlink the newer object.
pinned_name <- paste0("/kit55-pinned-", Sys.getpid())
old <- share_or_skip(1:3, pinned_name)
new <- shareData(4:6, pinned_name)
expect_true(clearData(old), info = "share-0055.015 older owner cleanup")
expect_identical(getData(pinned_name), 4:6, info = "share-0055.016 newer object survives")
expect_true(clearData(new), info = "share-0055.017 newer owner cleanup")

# issue #74: direct serialize()/unserialize() must round-trip the same payloads
# as the previous raw-connection path; the shared-memory format is unchanged.
share_payloads <- list(
  NULL,
  raw(0),
  as.raw(0:255),
  list(a = NULL, b = integer(0), c = NaN, d = NA_real_),
  factor(c("a", NA, "b"), levels = c("a", "b", "c")),
  structure(1:3, class = "kit_payload", label = "x"),
  data.frame(x = 1:3, y = I(list(1L, "a", NULL)))
)
for (i in seq_along(share_payloads)) {
  map <- paste0("/kit74-", Sys.getpid(), "-", i)
  handle <- tryCatch(shareData(share_payloads[[i]], map), error = function(err) err)
  if (inherits(handle, "error")) {
    # Only the first failure can mean shared memory is unavailable; after that
    # an error is a real serialization/round-trip bug and must not be skipped.
    if (i == 1L) exit_file("shared memory unavailable - skipping direct serialization tests")
    stop(handle)
  }
  expect_identical(getData(map), share_payloads[[i]],
                   info = paste0("share-0074.", sprintf("%03d", i)))
  expect_true(clearData(handle), info = paste0("share-0074.clear.", i))
}

# --- audit: a racing re-share must never produce a torn payload ---
# POSIX only (fork); every successful read must be one whole payload or the
# read fails cleanly. Errors are expected while the writer is mid-write.
if (.Platform$OS.type != "windows" && exists("mcfork", envir = asNamespace("parallel"))) {
  mcfork <- getFromNamespace("mcfork", "parallel")
  race_name <- paste0("/kit-race-", Sys.getpid())
  probe <- tryCatch(shareData(1L, race_name), error = function(err) NULL)
  if (!is.null(probe)) {
    invisible(getData(race_name))
    invisible(clearData(probe))
    done_file <- tempfile(pattern = "kit-race-done-")
    payload_a <- as.raw(rep(0L, 1000000L))
    payload_b <- as.raw(rep(255L, 1000000L))
    child <- mcfork()
    if (inherits(child, "masterProcess")) {
      h <- NULL
      for (i in 1:200) {
        h <- tryCatch(shareData(if (i %% 2L) payload_b else payload_a, race_name),
                      error = function(err) NULL)
        if (is.null(h)) break
      }
      writeLines("done", done_file)
      parallel::mcexit(0L)
    }
    torn <- 0L
    reads <- 0L
    t0 <- Sys.time()
    while (!file.exists(done_file) && reads < 5000L &&
           difftime(Sys.time(), t0, units = "secs") < 60) {
      v <- tryCatch(getData(race_name), error = function(err) NULL)
      if (!is.null(v)) {
        reads <- reads + 1L
        if (!all(v == as.raw(0L)) && !all(v == as.raw(255L))) torn <- torn + 1L
      }
    }
    invisible(parallel::mccollect(child))
    expect_identical(torn, 0L, info = "share-audit-race-001 torn reads")
    unlink(done_file)
  }
}
