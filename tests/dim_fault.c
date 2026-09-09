/* White-box allocation-failure regressions for DIM and named tables.
 * Run with tests/allocation_fault.sh (also part of scripts/run-tests.sh).
 */
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static int fail_after = -1;
static int allocation_fails(void) {
  if (fail_after < 0) return 0;
  return fail_after-- == 0;
}
static void *test_malloc(size_t size) {
  return allocation_fails() ? NULL : malloc(size);
}
static void *test_calloc(size_t count, size_t size) {
  return allocation_fails() ? NULL : calloc(count, size);
}
static void *test_realloc(void *ptr, size_t size) {
  return allocation_fails() ? NULL : realloc(ptr, size);
}
static char *test_strdup(const char *text) {
  return allocation_fails() ? NULL : strdup(text);
}
#define malloc test_malloc
#define calloc test_calloc
#define realloc test_realloc
#define strdup test_strdup
#include "../src/basic.c"
#undef malloc
#undef calloc
#undef realloc
#undef strdup

static void dim(BasicInterpreter *interp, const char *text) {
  Tokenizer tz;
  tokenizer_init(&tz, text);
  tokenizer_next(&tz);
  execute_dim(&tz, interp);
}

static void test_table_publication(void) {
  /* Both table growth and name duplication must fail without publishing an entry. */
  for (int array_table = 0; array_table <= 1; array_table++) {
    for (int failure = 0; failure < 2; failure++) {
      BasicInterpreter *interp = basic_create();
      assert(interp);
      fail_after = failure;
      if (array_table) {
        assert(!arrays_get(interp, "A", 1, 0));
        assert(interp->array_count == 0);
      } else {
        assert(!vars_get(interp, "A", 1));
        assert(interp->var_count == 0);
      }
      fail_after = -1;
      if (array_table) {
        assert(arrays_get(interp, "A", 1, 0));
        assert(interp->array_count == 1);
      } else {
        assert(vars_get(interp, "A", 1));
        assert(interp->var_count == 1);
      }
      basic_destroy(interp);
    }
  }
}

int main(void) {
  test_table_publication();
  for (int existing = 0; existing <= 1; existing++) {
    int reached_success = 0;
    for (int failure = 0; failure < 10; failure++) {
      BasicInterpreter *interp = basic_create();
      assert(interp);
      Value *original = NULL;
      if (existing) {
        dim(interp, "S$(1)");
        assert(!interp->error);
        Array *array = arrays_find(interp, "S$");
        value_free(&array->values[1]);
        array->values[1] = value_string("KEPT", 4);
        original = array->values;
      }
      fail_after = failure;
      dim(interp, "S$(2)");
      fail_after = -1;
      Array *array = arrays_find(interp, "S$");
      if (interp->error) {
        assert(strcmp(interp->error_msg, "OUT OF MEMORY") == 0);
        assert(interp->array_count == (size_t)existing);
        if (existing) {
          assert(array->values == original);
          assert(array->size == 2 && array->dim1 == 2 && array->dim2 == 0);
          assert(strcmp(array->values[1].string, "KEPT") == 0);
        } else {
          assert(!array);
        }
        interp->error = 0;
        dim(interp, "S$(0)");
        assert(!interp->error);
      } else {
        assert(array && array->size == 3);
        for (size_t i = 0; i < array->size; i++) {
          assert(array->values[i].string && !array->values[i].string[0]);
        }
        reached_success = 1;
      }
      basic_destroy(interp);
      if (reached_success) break;
    }
    assert(reached_success);
  }
  return 0;
}
