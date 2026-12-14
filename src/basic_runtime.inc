static int parse_variable_target(Tokenizer *tz, BasicInterpreter *interp, char *out_name, size_t out_size,
                                 int *is_array, int *index1, int *has_index2, int *index2) {
  if (tz->current.type != TOK_IDENT) {
    runtime_error(interp, "SYNTAX ERROR");
    return 0;
  }
  snprintf(out_name, out_size, "%s", tz->current.text);
  tokenizer_next(tz);
  if (token_is(tz, TOK_LPAREN, NULL)) {
    *is_array = 1;
    *has_index2 = 0;
    *index2 = 0;

    tokenizer_next(tz);
    Value idx_val = parse_expression(tz, interp);
    *index1 = value_to_int(interp, &idx_val);
    value_free(&idx_val);
    if (interp->error) return 0;

    if (token_is(tz, TOK_COMMA, NULL)) {
      tokenizer_next(tz);
      Value idx2_val = parse_expression(tz, interp);
      *has_index2 = 1;
      *index2 = value_to_int(interp, &idx2_val);
      value_free(&idx2_val);
      if (interp->error) return 0;
    }

    if (!token_is(tz, TOK_RPAREN, NULL)) {
      runtime_error(interp, "SYNTAX ERROR");
      return 0;
    }
    tokenizer_next(tz);
  } else {
    *is_array = 0;
    *index1 = 0;
    *has_index2 = 0;
    *index2 = 0;
  }
  return 1;
}

static int assign_target_value(BasicInterpreter *interp, const char *name, int is_array, int index1,
                               int has_index2, int index2, Value *value,
                               const char *missing_array_error) {
  int is_string = name[strlen(name) - 1] == '$';

  if (is_array) {
    Array *array = arrays_find(interp, name);
    size_t linear_index = 0;
    if (!array) {
      value_free(value);
      runtime_error(interp, missing_array_error ? missing_array_error : "BAD SUBSCRIPT");
      return 0;
    }
    if (!array_resolve_index(array, index1, has_index2, index2, &linear_index)) {
      value_free(value);
      runtime_error(interp, "BAD SUBSCRIPT");
      return 0;
    }
    if (is_string && value->type != VAL_STRING) {
      value_free(value);
      runtime_error(interp, "TYPE MISMATCH");
      return 0;
    }
    if (!is_string && value->type != VAL_NUMBER) {
      value_free(value);
      runtime_error(interp, "TYPE MISMATCH");
      return 0;
    }
    value_free(&array->values[linear_index]);
    array->values[linear_index] = *value;
    return 1;
  }

  Variable *var = vars_get(interp, name, 1);
  if (!var) {
    value_free(value);
    runtime_error(interp, "OUT OF MEMORY");
    return 0;
  }
  if (is_string && value->type != VAL_STRING) {
    value_free(value);
    runtime_error(interp, "TYPE MISMATCH");
    return 0;
  }
  if (!is_string && value->type != VAL_NUMBER) {
    value_free(value);
    runtime_error(interp, "TYPE MISMATCH");
    return 0;
  }
  value_free(&var->value);
  var->value = *value;
  return 1;
}

static void data_list_append(DataList *data, Value value) {
  if (!grow_array_capacity((void **)&data->items, sizeof(Value), &data->capacity, data->count + 1,
                           16)) {
    value_free(&value);
    return;
  }
  data->items[data->count++] = value;
}

static void parse_data_statement(Tokenizer *tz, BasicInterpreter *interp, DataList *data) {
  while (tz->current.type != TOK_EOF) {
    if (tz->current.type == TOK_STRING) {
      Value val = value_string(tz->current.string, strlen(tz->current.string));
      data_list_append(data, val);
      tokenizer_next(tz);
    } else {
      Value val = parse_expression(tz, interp);
      data_list_append(data, val);
    }
    if (token_is(tz, TOK_COMMA, NULL)) {
      tokenizer_next(tz);
      continue;
    }
    break;
  }
}

static void parse_data_discard(Tokenizer *tz, BasicInterpreter *interp) {
  while (tz->current.type != TOK_EOF) {
    if (tz->current.type == TOK_STRING) {
      tokenizer_next(tz);
    } else {
      Value val = parse_expression(tz, interp);
      value_free(&val);
    }
    if (token_is(tz, TOK_COMMA, NULL)) {
      tokenizer_next(tz);
      continue;
    }
    break;
  }
}

/* Stored execution borrows program tokens and saves array indices in its stacks. */
static int require_direct_mode(BasicInterpreter *interp) {
  if (interp->in_program) {
    runtime_error(interp, "ILLEGAL DIRECT");
    return 0;
  }
  return 1;
}

static void invalidate_program_state(BasicInterpreter *interp) {
  interp->can_continue = 0;
  interp->continue_index = 0;
  for_stack_free(interp);
  gosub_stack_free(interp);
  data_list_free(&interp->data);
}

static void reset_runtime(BasicInterpreter *interp, int reset_variables) {
  interp->stop = 0;
  interp->error = 0;
  interp->error_msg[0] = '\0';
  interp->data.cursor = 0;
  interp->key_line_pos = 0;
  interp->key_line_len = 0;
  for_stack_free(interp);
  gosub_stack_free(interp);
  if (reset_variables) {
    vars_free(interp);
    arrays_free(interp);
    functions_free(interp);
    interp->can_continue = 0;
    interp->continue_index = 0;
  }
}

static int basic_save_file(BasicInterpreter *interp, const char *path);
static void basic_list_filtered(BasicInterpreter *interp, int has_start, int start_line, int has_end, int end_line);
static void basic_delete_filtered(BasicInterpreter *interp, int has_start, int start_line, int has_end, int end_line);
static void basic_find_text(BasicInterpreter *interp, const char *needle);
static int parse_line_range(Tokenizer *tz, BasicInterpreter *interp, int allow_single, int *has_start, int *start_line, int *has_end, int *end_line);
static void basic_continue(BasicInterpreter *interp);
static int basic_renum(BasicInterpreter *interp, int start_line, int step);

static int parse_line_range(Tokenizer *tz, BasicInterpreter *interp, int allow_single,
                            int *has_start, int *start_line, int *has_end, int *end_line) {
  *has_start = 0;
  *has_end = 0;
  *start_line = 0;
  *end_line = 0;

  if (tz->current.type == TOK_NUMBER) {
    *has_start = 1;
    *start_line = number_to_int(interp, tz->current.number);
    if (interp->error) return 0;
    tokenizer_next(tz);
  }

  if (token_is(tz, TOK_OP, "-")) {
    tokenizer_next(tz);
    if (tz->current.type == TOK_NUMBER) {
      *has_end = 1;
      *end_line = number_to_int(interp, tz->current.number);
      if (interp->error) return 0;
      tokenizer_next(tz);
    } else if (tz->current.type != TOK_EOF) {
      runtime_error(interp, "SYNTAX ERROR");
      return 0;
    }
    if (!*has_start && !*has_end) {
      runtime_error(interp, "SYNTAX ERROR");
      return 0;
    }
  } else if (*has_start && allow_single) {
    *has_end = 1;
    *end_line = *start_line;
  }

  if (!*has_start && !*has_end) {
    runtime_error(interp, "SYNTAX ERROR");
    return 0;
  }

  if (tz->current.type != TOK_EOF) {
    runtime_error(interp, "SYNTAX ERROR");
    return 0;
  }

  return 1;
}

typedef enum {
  RENUM_SCAN_NORMAL,
  RENUM_SCAN_EXPECT_SINGLE,
  RENUM_SCAN_ON_WAIT_DISPATCH,
  RENUM_SCAN_ON_TARGETS
} RenumScanMode;

typedef struct {
  size_t start;
  size_t length;
  int replacement;
} RenumReplacement;

static int renum_lookup_line(const int *old_numbers, const int *new_numbers, size_t count,
                             int old_value, int *new_value) {
  size_t left = 0;
  size_t right = count;
  while (left < right) {
    size_t mid = left + (right - left) / 2;
    if (old_numbers[mid] == old_value) {
      *new_value = new_numbers[mid];
      return 1;
    }
    if (old_numbers[mid] < old_value) {
      left = mid + 1;
    } else {
      right = mid;
    }
  }
  return 0;
}

static char *renum_rewrite_line_text(BasicInterpreter *interp, const ProgramLine *line,
                                     const int *old_numbers,
                                     const int *new_numbers,
                                     size_t line_count) {
  if (!line || !line->text || !line->tokens || line->token_count == 0) {
    return strdup("");
  }

  RenumReplacement *repls = (RenumReplacement *)calloc(line->token_count, sizeof(RenumReplacement));
  if (!repls) {
    return NULL;
  }

  size_t repl_count = 0;
  RenumScanMode mode = RENUM_SCAN_NORMAL;
  int on_expect_number = 0;

  for (size_t i = 0; i < line->token_count; i++) {
    const Token *tok = &line->tokens[i];
    int consumed = 0;

    if (tok->type == TOK_EOF) {
      break;
    }

    if (tok->type == TOK_COLON) {
      mode = RENUM_SCAN_NORMAL;
      on_expect_number = 0;
      continue;
    }

    if (tok->type == TOK_IDENT && strcmp(tok->text, "REM") == 0) {
      break;
    }

    if (mode == RENUM_SCAN_ON_WAIT_DISPATCH && tok->type == TOK_IDENT &&
        (strcmp(tok->text, "GOTO") == 0 || strcmp(tok->text, "GOSUB") == 0)) {
      mode = RENUM_SCAN_ON_TARGETS;
      on_expect_number = 1;
      consumed = 1;
    } else if (mode == RENUM_SCAN_ON_TARGETS) {
      if (tok->type == TOK_NUMBER && on_expect_number) {
        int old_target = number_to_int(interp, tok->number);
        if (interp->error) { free(repls); return NULL; }
        int new_target = 0;
        if (renum_lookup_line(old_numbers, new_numbers, line_count, old_target, &new_target) &&
            new_target != old_target) {
          const char *token_start = line->text + tok->start;
          char *endptr = NULL;
          strtof(token_start, &endptr);
          if (endptr && endptr > token_start) {
            repls[repl_count].start = tok->start;
            repls[repl_count].length = (size_t)(endptr - token_start);
            repls[repl_count].replacement = new_target;
            repl_count++;
          }
        }
        on_expect_number = 0;
        consumed = 1;
      } else if (tok->type == TOK_COMMA) {
        on_expect_number = 1;
        consumed = 1;
      } else {
        mode = RENUM_SCAN_NORMAL;
        on_expect_number = 0;
      }
    }

    if (mode == RENUM_SCAN_EXPECT_SINGLE) {
      if (tok->type == TOK_NUMBER) {
        int old_target = number_to_int(interp, tok->number);
        if (interp->error) { free(repls); return NULL; }
        int new_target = 0;
        if (renum_lookup_line(old_numbers, new_numbers, line_count, old_target, &new_target) &&
            new_target != old_target) {
          const char *token_start = line->text + tok->start;
          char *endptr = NULL;
          strtof(token_start, &endptr);
          if (endptr && endptr > token_start) {
            repls[repl_count].start = tok->start;
            repls[repl_count].length = (size_t)(endptr - token_start);
            repls[repl_count].replacement = new_target;
            repl_count++;
          }
        }
        mode = RENUM_SCAN_NORMAL;
        consumed = 1;
      } else {
        mode = RENUM_SCAN_NORMAL;
      }
    }

    if (consumed) {
      continue;
    }

    if (tok->type == TOK_IDENT && mode == RENUM_SCAN_NORMAL) {
      if (strcmp(tok->text, "GOTO") == 0 || strcmp(tok->text, "GOSUB") == 0 ||
          strcmp(tok->text, "THEN") == 0) {
        mode = RENUM_SCAN_EXPECT_SINGLE;
      } else if (strcmp(tok->text, "ON") == 0) {
        mode = RENUM_SCAN_ON_WAIT_DISPATCH;
      }
    }
  }

  if (repl_count == 0) {
    free(repls);
    return strdup(line->text);
  }

  size_t original_len = strlen(line->text);
  size_t new_len = original_len;
  char number_buf[32];
  for (size_t i = 0; i < repl_count; i++) {
    int printed = snprintf(number_buf, sizeof(number_buf), "%d", repls[i].replacement);
    if (printed < 0) {
      free(repls);
      return NULL;
    }
    new_len += (size_t)printed;
    if (new_len < (size_t)printed || new_len < repls[i].length) {
      free(repls);
      return NULL;
    }
    new_len -= repls[i].length;
  }

  char *rewritten = (char *)malloc(new_len + 1);
  if (!rewritten) {
    free(repls);
    return NULL;
  }

  size_t src_cursor = 0;
  size_t dst_cursor = 0;
  for (size_t i = 0; i < repl_count; i++) {
    const RenumReplacement *rep = &repls[i];
    if (rep->start < src_cursor || rep->start > original_len || rep->start + rep->length > original_len) {
      free(repls);
      free(rewritten);
      return NULL;
    }
    size_t unchanged_len = rep->start - src_cursor;
    memcpy(rewritten + dst_cursor, line->text + src_cursor, unchanged_len);
    dst_cursor += unchanged_len;

    int printed = snprintf(number_buf, sizeof(number_buf), "%d", rep->replacement);
    if (printed < 0) {
      free(repls);
      free(rewritten);
      return NULL;
    }
    memcpy(rewritten + dst_cursor, number_buf, (size_t)printed);
    dst_cursor += (size_t)printed;
    src_cursor = rep->start + rep->length;
  }

  memcpy(rewritten + dst_cursor, line->text + src_cursor, original_len - src_cursor);
  dst_cursor += original_len - src_cursor;
  rewritten[dst_cursor] = '\0';

  free(repls);
  return rewritten;
}

static int basic_renum(BasicInterpreter *interp, int start_line, int step) {
  if (start_line <= 0 || step <= 0) {
    runtime_error(interp, "BAD ARGUMENTS");
    return 0;
  }

  if (interp->program.count == 0) {
    invalidate_program_state(interp);
    return 1;
  }

  size_t count = interp->program.count;
  int *old_numbers = (int *)malloc(count * sizeof(int));
  int *new_numbers = (int *)malloc(count * sizeof(int));
  char **rewritten_texts = (char **)calloc(count, sizeof(char *));
  if (!old_numbers || !new_numbers || !rewritten_texts) {
    free(old_numbers);
    free(new_numbers);
    free(rewritten_texts);
    runtime_error(interp, "OUT OF MEMORY");
    return 0;
  }

  for (size_t i = 0; i < count; i++) {
    long long candidate = (long long)start_line + (long long)i * (long long)step;
    if (candidate > 2147483647LL) {
      for (size_t j = 0; j < count; j++) {
        free(rewritten_texts[j]);
      }
      free(old_numbers);
      free(new_numbers);
      free(rewritten_texts);
      runtime_error(interp, "BAD ARGUMENTS");
      return 0;
    }
    old_numbers[i] = interp->program.lines[i].number;
    new_numbers[i] = (int)candidate;
  }

  for (size_t i = 0; i < count; i++) {
    rewritten_texts[i] = renum_rewrite_line_text(interp, &interp->program.lines[i], old_numbers, new_numbers, count);
    if (!rewritten_texts[i]) {
      for (size_t j = 0; j < count; j++) {
        free(rewritten_texts[j]);
      }
      free(old_numbers);
      free(new_numbers);
      free(rewritten_texts);
      if (!interp->error) runtime_error(interp, "OUT OF MEMORY");
      return 0;
    }
  }

  Program new_program;
  program_init(&new_program);
  int ok = 1;
  for (size_t i = 0; i < count; i++) {
    if (!program_set_line(&new_program, new_numbers[i], rewritten_texts[i])) {
      ok = 0;
      break;
    }
  }

  for (size_t i = 0; i < count; i++) {
    free(rewritten_texts[i]);
  }
  free(rewritten_texts);
  free(old_numbers);
  free(new_numbers);

  if (!ok) {
    program_free(&new_program);
    runtime_error(interp, "OUT OF MEMORY");
    return 0;
  }

  invalidate_program_state(interp);
  program_free(&interp->program);
  interp->program = new_program;
  return 1;
}

static void execute_statement(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index);
static void execute_goto(BasicInterpreter *interp, size_t *next_line_index, int line_number);

static void execute_def(Tokenizer *tz, BasicInterpreter *interp) {
  if (tz->current.type != TOK_IDENT || strncmp(tz->current.text, "FN", 2) != 0) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  char fn_name[128];
  snprintf(fn_name, sizeof(fn_name), "%s", tz->current.text);
  tokenizer_next(tz);
  if (!token_is(tz, TOK_LPAREN, NULL)) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  tokenizer_next(tz);
  if (tz->current.type != TOK_IDENT) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  char arg_name[128];
  snprintf(arg_name, sizeof(arg_name), "%s", tz->current.text);
  tokenizer_next(tz);
  if (!token_is(tz, TOK_RPAREN, NULL)) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  tokenizer_next(tz);
  if (!token_is(tz, TOK_OP, "=")) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  tokenizer_next(tz);
  if (tz->current.type == TOK_EOF || tz->current.type == TOK_COLON) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  size_t expr_start = tz->token_start;
  while (tz->current.type != TOK_EOF && tz->current.type != TOK_COLON) {
    tokenizer_next(tz);
  }
  size_t expr_end = tz->token_start;
  while (expr_end > expr_start && isspace((unsigned char)tz->input[expr_end - 1])) {
    expr_end--;
  }
  if (expr_end <= expr_start) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  size_t expr_len = expr_end - expr_start;
  char *expr = (char *)malloc(expr_len + 1);
  if (!expr) {
    runtime_error(interp, "OUT OF MEMORY");
    return;
  }
  memcpy(expr, tz->input + expr_start, expr_len);
  expr[expr_len] = '\0';
  int ok = functions_set(interp, fn_name, arg_name, expr);
  free(expr);
  if (!ok) {
    runtime_error(interp, "OUT OF MEMORY");
  }
}

static void execute_statement_list(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  while (tz->current.type != TOK_EOF && !interp->stop && !interp->error) {
    if (tz->stop_at_else && token_is(tz, TOK_IDENT, "ELSE")) return;
    execute_statement(tz, interp, next_line_index);
    if (interp->stop || interp->error || tz->repeat_loop) return;
    if (tz->stop_at_else && token_is(tz, TOK_IDENT, "ELSE")) return;
    if (tz->current.type != TOK_EOF && tz->current.type != TOK_COLON) {
      runtime_error_at_token(interp, tz, "SYNTAX ERROR");
      return;
    }
    if (tz->current.type == TOK_COLON) {
      tokenizer_next(tz);
      continue;
    }
    break;
  }
}

static void execute_statement_list_until_else(Tokenizer *tz, BasicInterpreter *interp,
                                              size_t *next_line_index, int stop_at_else) {
  if (tz->current.type == TOK_NUMBER) {
    int line_number = number_to_int(interp, tz->current.number);
    if (interp->error) return;
    tokenizer_next(tz);
    if (tz->current.type != TOK_EOF && !(stop_at_else && token_is(tz, TOK_IDENT, "ELSE"))) {
      runtime_error_at_token(interp, tz, "SYNTAX ERROR");
      return;
    }
    execute_goto(interp, next_line_index, line_number);
    return;
  }

  int previous = tz->stop_at_else;
  tz->stop_at_else = stop_at_else;
  execute_statement_list(tz, interp, next_line_index);
  tz->stop_at_else = previous;
}

static void execute_print(Tokenizer *tz, BasicInterpreter *interp) {
  int newline = 1;
  int column = 1;

  while (tz->current.type != TOK_EOF && tz->current.type != TOK_COLON) {
    if (tz->current.type == TOK_SEMICOLON) {
      newline = 0;
      tokenizer_next(tz);
      continue;
    }
    if (tz->current.type == TOK_COMMA) {
      basic_terminal_write(interp->terminal, " ");
      column++;
      tokenizer_next(tz);
      continue;
    }

    if (token_is(tz, TOK_IDENT, "TAB") || token_is(tz, TOK_IDENT, "SPC")) {
      int is_tab = token_is(tz, TOK_IDENT, "TAB");
      int spaces;
      tokenizer_next(tz);
      if (!token_is(tz, TOK_LPAREN, NULL)) {
        runtime_error(interp, "SYNTAX ERROR");
        return;
      }
      tokenizer_next(tz);
      Value arg = parse_expression(tz, interp);
      if (interp->error) {
        value_free(&arg);
        return;
      }
      if (arg.type != VAL_NUMBER) {
        value_free(&arg);
        runtime_error(interp, "TYPE MISMATCH");
        return;
      }
      if (!token_is(tz, TOK_RPAREN, NULL)) {
        value_free(&arg);
        runtime_error(interp, "SYNTAX ERROR");
        return;
      }
      tokenizer_next(tz);

      if (is_tab) {
        int target_column = value_to_int(interp, &arg);
        if (target_column < 1) {
          target_column = 1;
        }
        spaces = target_column - column;
        if (spaces <= 0) {
          spaces = 1;
        }
      } else {
        spaces = value_to_int(interp, &arg);
        if (spaces < 0) {
          spaces = 0;
        }
      }
      value_free(&arg);
      if (interp->error) return;

      for (int i = 0; i < spaces; i++) {
        basic_terminal_write(interp->terminal, " ");
      }
      column += spaces;
      newline = 1;
    } else {
      Value val = parse_expression(tz, interp);
      if (interp->error) {
        value_free(&val);
        return;
      }
      if (val.type == VAL_STRING) {
        const char *text = val.string ? val.string : "";
        basic_terminal_printf(interp->terminal, "%s", text);
        column += (int)strlen(text);
      } else {
        char number_text[64];
        snprintf(number_text, sizeof(number_text), "%g", val.number);
        basic_terminal_write(interp->terminal, number_text);
        column += (int)strlen(number_text);
      }
      value_free(&val);
      newline = 1;
    }

    if (tz->current.type == TOK_COMMA) {
      basic_terminal_write(interp->terminal, " ");
      column++;
      tokenizer_next(tz);
    } else if (tz->current.type == TOK_SEMICOLON) {
      newline = 0;
      tokenizer_next(tz);
    } else {
      break;
    }
  }
  if (newline) {
    basic_terminal_write(interp->terminal, "\n");
  }
  basic_terminal_flush(interp->terminal);
}

static void execute_input(Tokenizer *tz, BasicInterpreter *interp) {
  char line[512];
  char prompt[256] = "? ";

  if (tz->current.type == TOK_STRING) {
    snprintf(prompt, sizeof(prompt), "%s", tz->current.string);
    tokenizer_next(tz);
    if (tz->current.type != TOK_SEMICOLON && tz->current.type != TOK_COMMA) {
      runtime_error(interp, "SYNTAX ERROR");
      return;
    }
    tokenizer_next(tz);
  }

  if (tz->current.type == TOK_EOF) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }

  basic_terminal_write(interp->terminal, prompt);
  basic_terminal_flush(interp->terminal);
  if (!basic_terminal_read_line(interp->terminal, line, sizeof(line))) {
    runtime_error(interp, "INPUT ERROR");
    return;
  }
  char *newline = strchr(line, '\n');
  if (newline) {
    *newline = '\0';
  }

  char *cursor = line;
  while (tz->current.type != TOK_EOF) {
    char name[128];
    int is_array = 0;
    int index1 = 0;
    int has_index2 = 0;
    int index2 = 0;
    if (!parse_variable_target(tz, interp, name, sizeof(name), &is_array, &index1, &has_index2, &index2)) {
      return;
    }
    char *field = cursor;
    char *comma = strchr(cursor, ',');
    if (comma) {
      *comma = '\0';
      cursor = comma + 1;
    } else {
      cursor = line + strlen(line);
    }
    while (isspace((unsigned char)*field)) field++;
    char *end = field + strlen(field);
    while (end > field && isspace((unsigned char)end[-1])) {
      end[-1] = '\0';
      end--;
    }

    int is_string = name[strlen(name) - 1] == '$';
    Value value;
    if (is_string) {
      if (field[0] == '"' && end - field >= 2 && end[-1] == '"') {
        field++;
        end[-1] = '\0';
      }
      value = value_string(field, strlen(field));
    } else {
      value = value_number(strtof(field, NULL));
    }

    if (!assign_target_value(interp, name, is_array, index1, has_index2, index2, &value,
                             "BAD SUBSCRIPT")) {
      return;
    }

    if (tz->current.type == TOK_COMMA) {
      tokenizer_next(tz);
      continue;
    }
    break;
  }
}

static int parse_row_column_args(Tokenizer *tz, BasicInterpreter *interp, int *row, int *column) {
  Value row_val = parse_expression(tz, interp);
  Value col_val;
  if (interp->error) {
    value_free(&row_val);
    return 0;
  }
  if (row_val.type != VAL_NUMBER) {
    value_free(&row_val);
    runtime_error(interp, "TYPE MISMATCH");
    return 0;
  }
  if (!token_is(tz, TOK_COMMA, NULL)) {
    value_free(&row_val);
    runtime_error(interp, "SYNTAX ERROR");
    return 0;
  }
  tokenizer_next(tz);
  col_val = parse_expression(tz, interp);
  if (interp->error) {
    value_free(&row_val);
    value_free(&col_val);
    return 0;
  }
  if (col_val.type != VAL_NUMBER) {
    value_free(&row_val);
    value_free(&col_val);
    runtime_error(interp, "TYPE MISMATCH");
    return 0;
  }
  *row = value_to_int(interp, &row_val);
  *column = value_to_int(interp, &col_val);
  value_free(&row_val);
  value_free(&col_val);
  return !interp->error;
}

static void execute_cls(BasicInterpreter *interp) {
  basic_screen_clear(interp->screen);
  basic_terminal_clear(interp->terminal);
  basic_terminal_flush(interp->terminal);
}

static void execute_locate(Tokenizer *tz, BasicInterpreter *interp) {
  int row = 1;
  int column = 1;
  if (!parse_row_column_args(tz, interp, &row, &column)) {
    return;
  }
  basic_screen_set_cursor(interp->screen, row, column);
  basic_terminal_move(interp->terminal, row, column);
  basic_terminal_flush(interp->terminal);
}

static void execute_color(Tokenizer *tz, BasicInterpreter *interp) {
  Value fg_val = parse_expression(tz, interp);
  Value bg_val;
  int fg;
  int bg = -1;
  if (interp->error) {
    value_free(&fg_val);
    return;
  }
  if (fg_val.type != VAL_NUMBER) {
    value_free(&fg_val);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  fg = value_to_int(interp, &fg_val);
  value_free(&fg_val);
  if (interp->error) return;

  if (token_is(tz, TOK_COMMA, NULL)) {
    tokenizer_next(tz);
    bg_val = parse_expression(tz, interp);
    if (interp->error) {
      value_free(&bg_val);
      return;
    }
    if (bg_val.type != VAL_NUMBER) {
      value_free(&bg_val);
      runtime_error(interp, "TYPE MISMATCH");
      return;
    }
    bg = value_to_int(interp, &bg_val);
    value_free(&bg_val);
    if (interp->error) return;
  }

  basic_screen_set_color(interp->screen, fg, bg);
  basic_terminal_color(interp->terminal, fg, bg);
  basic_terminal_flush(interp->terminal);
}

static void execute_print_at(Tokenizer *tz, BasicInterpreter *interp) {
  int row = 1;
  int column = 1;
  int newline = 1;
  if (!parse_row_column_args(tz, interp, &row, &column)) {
    return;
  }

  basic_screen_set_cursor(interp->screen, row, column);
  if (token_is(tz, TOK_COMMA, NULL)) {
    tokenizer_next(tz);
  }

  while (tz->current.type != TOK_EOF && tz->current.type != TOK_COLON) {
    if (tz->current.type == TOK_SEMICOLON) {
      newline = 0;
      tokenizer_next(tz);
      continue;
    }
    if (tz->current.type == TOK_COMMA) {
      basic_screen_write_char(interp->screen, ' ');
      tokenizer_next(tz);
      continue;
    }

    Value val = parse_expression(tz, interp);
    if (interp->error) {
      value_free(&val);
      return;
    }
    if (val.type == VAL_STRING) {
      basic_screen_write_text(interp->screen, val.string ? val.string : "");
    } else {
      char number_text[64];
      snprintf(number_text, sizeof(number_text), "%g", val.number);
      basic_screen_write_text(interp->screen, number_text);
    }
    value_free(&val);
    newline = 1;
    if (tz->current.type == TOK_COMMA) {
      basic_screen_write_char(interp->screen, ' ');
      tokenizer_next(tz);
    } else if (tz->current.type == TOK_SEMICOLON) {
      newline = 0;
      tokenizer_next(tz);
    } else {
      break;
    }
  }
  if (newline) {
    basic_screen_write_char(interp->screen, '\n');
  }
  basic_screen_present(interp->screen, interp->terminal);
}

static char screen_command_char(BasicInterpreter *interp, Value *value) {
  char result = '*';
  if (value->type == VAL_STRING) {
    if (value->string && value->string[0] != '\0') {
      result = value->string[0];
    }
    return result;
  }
  result = (char)(value_to_int(interp, value) & 0xFF);
  if (result == '\0') {
    result = '*';
  }
  return result;
}

static void execute_plot(Tokenizer *tz, BasicInterpreter *interp) {
  int row = 1;
  int column = 1;
  char ch = '*';
  if (!parse_row_column_args(tz, interp, &row, &column)) {
    return;
  }
  if (token_is(tz, TOK_COMMA, NULL)) {
    Value char_val;
    tokenizer_next(tz);
    char_val = parse_expression(tz, interp);
    if (interp->error) {
      value_free(&char_val);
      return;
    }
    ch = screen_command_char(interp, &char_val);
    value_free(&char_val);
    if (interp->error) return;
  }
  basic_screen_put(interp->screen, row, column, ch);
  basic_screen_present(interp->screen, interp->terminal);
}

static void execute_line(Tokenizer *tz, BasicInterpreter *interp) {
  int row0 = 1;
  int col0 = 1;
  int row1 = 1;
  int col1 = 1;
  int dr;
  int dc;
  int step_r;
  int step_c;
  int err;
  char ch = '*';
  if (!parse_row_column_args(tz, interp, &row0, &col0)) {
    return;
  }
  if (!token_is(tz, TOK_COMMA, NULL)) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  tokenizer_next(tz);
  if (!parse_row_column_args(tz, interp, &row1, &col1)) {
    return;
  }
  if (token_is(tz, TOK_COMMA, NULL)) {
    Value char_val;
    tokenizer_next(tz);
    char_val = parse_expression(tz, interp);
    if (interp->error) {
      value_free(&char_val);
      return;
    }
    ch = screen_command_char(interp, &char_val);
    value_free(&char_val);
    if (interp->error) return;
  }

  /* Bound both the arithmetic and the work to the virtual screen. */
  size_t height = basic_screen_height(interp->screen);
  size_t width = basic_screen_width(interp->screen);
  if (row0 < 1 || row1 < 1 || col0 < 1 || col1 < 1 ||
      (size_t)row0 > height || (size_t)row1 > height ||
      (size_t)col0 > width || (size_t)col1 > width) {
    runtime_error(interp, "ILLEGAL QUANTITY");
    return;
  }

  dr = abs(row1 - row0);
  dc = abs(col1 - col0);
  step_r = row0 < row1 ? 1 : -1;
  step_c = col0 < col1 ? 1 : -1;
  err = (dr > dc ? dr : -dc) / 2;

  while (1) {
    int err2;
    basic_screen_put(interp->screen, row0, col0, ch);
    if (row0 == row1 && col0 == col1) {
      break;
    }
    err2 = err;
    if (err2 > -dr) {
      err -= dc;
      row0 += step_r;
    }
    if (err2 < dc) {
      err += dr;
      col0 += step_c;
    }
  }
  basic_screen_present(interp->screen, interp->terminal);
}

static void execute_let(Tokenizer *tz, BasicInterpreter *interp) {
  char name[128];
  int is_array = 0;
  int index1 = 0;
  int has_index2 = 0;
  int index2 = 0;
  if (!parse_variable_target(tz, interp, name, sizeof(name), &is_array, &index1, &has_index2, &index2)) {
    return;
  }
  if (!token_is(tz, TOK_OP, "=")) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  tokenizer_next(tz);
  Value value = parse_expression(tz, interp);
  if (interp->error) {
    value_free(&value);
    return;
  }
  if (!assign_target_value(interp, name, is_array, index1, has_index2, index2, &value,
                           "UNDEF'D STATEMENT")) {
    return;
  }
}

static void execute_if(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  Value condition = parse_expression(tz, interp);
  int truthy = (condition.type == VAL_NUMBER ? condition.number != 0.0f : condition.length != 0);
  value_free(&condition);
  if (!token_is(tz, TOK_IDENT, "THEN")) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  tokenizer_next(tz);

  if (truthy) {
    execute_statement_list_until_else(tz, interp, next_line_index, 1);
    if (interp->error || interp->stop || tz->repeat_loop) {
      return;
    }
    if (token_is(tz, TOK_IDENT, "ELSE")) {
      while (tz->current.type != TOK_EOF) {
        tokenizer_next(tz);
      }
    }
    return;
  }

  while (tz->current.type != TOK_EOF && !token_is(tz, TOK_IDENT, "ELSE")) {
    tokenizer_next(tz);
  }
  if (!token_is(tz, TOK_IDENT, "ELSE")) {
    return;
  }
  tokenizer_next(tz);
  execute_statement_list_until_else(tz, interp, next_line_index, 0);
}

static void execute_goto(BasicInterpreter *interp, size_t *next_line_index, int line_number) {
  int found = 0;
  size_t idx = program_find_index(&interp->program, line_number, &found);
  if (!found) {
    runtime_error(interp, "UNDEF'D STATEMENT");
    return;
  }
  *next_line_index = idx;
}

static int gosub_push(BasicInterpreter *interp, size_t return_index) {
  if (!grow_array_capacity((void **)&interp->gosub_stack, sizeof(GosubFrame),
                           &interp->gosub_capacity, interp->gosub_count + 1, 8)) {
    runtime_error(interp, "OUT OF MEMORY");
    return 0;
  }
  interp->gosub_stack[interp->gosub_count++].return_index = return_index;
  return 1;
}

static void execute_on(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  Value selector = parse_expression(tz, interp);
  if (interp->error) {
    value_free(&selector);
    return;
  }
  if (selector.type != VAL_NUMBER) {
    value_free(&selector);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  int branch = value_to_int(interp, &selector);
  value_free(&selector);
  if (interp->error) return;

  if (!token_is(tz, TOK_IDENT, "GOTO") && !token_is(tz, TOK_IDENT, "GOSUB")) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  int is_gosub = token_is(tz, TOK_IDENT, "GOSUB");
  tokenizer_next(tz);

  int ordinal = 1;
  int target_line = 0;
  int has_target = 0;
  while (1) {
    if (tz->current.type != TOK_NUMBER) {
      runtime_error(interp, "SYNTAX ERROR");
      return;
    }
    if (ordinal == branch) {
      target_line = number_to_int(interp, tz->current.number);
      if (interp->error) return;
      has_target = 1;
    }
    ordinal++;
    tokenizer_next(tz);
    if (token_is(tz, TOK_COMMA, NULL)) {
      tokenizer_next(tz);
      continue;
    }
    break;
  }

  if (!has_target || branch < 1) {
    return;
  }
  if (is_gosub && !gosub_push(interp, *next_line_index)) {
    return;
  }
  execute_goto(interp, next_line_index, target_line);
}

static void execute_for(Tokenizer *tz, BasicInterpreter *interp, size_t next_index) {
  char name[128];
  int is_array = 0;
  int index1 = 0;
  int has_index2 = 0;
  int index2 = 0;
  if (!parse_variable_target(tz, interp, name, sizeof(name), &is_array, &index1, &has_index2, &index2)) {
    return;
  }
  if (is_array) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  if (!token_is(tz, TOK_OP, "=")) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  tokenizer_next(tz);
  Value start = parse_expression(tz, interp);
  if (start.type != VAL_NUMBER) {
    value_free(&start);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  if (!token_is(tz, TOK_IDENT, "TO")) {
    value_free(&start);
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  tokenizer_next(tz);
  Value limit = parse_expression(tz, interp);
  if (limit.type != VAL_NUMBER) {
    value_free(&start);
    value_free(&limit);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  Value step = value_number(1.0f);
  if (token_is(tz, TOK_IDENT, "STEP")) {
    tokenizer_next(tz);
    value_free(&step);
    step = parse_expression(tz, interp);
    if (step.type != VAL_NUMBER) {
      value_free(&start);
      value_free(&limit);
      value_free(&step);
      runtime_error(interp, "TYPE MISMATCH");
      return;
    }
    if (step.number == 0.0f) {
      value_free(&start);
      value_free(&limit);
      value_free(&step);
      runtime_error(interp, "BAD ARGUMENTS");
      return;
    }
  }
  if (name[strlen(name) - 1] == '$') {
    value_free(&start);
    value_free(&limit);
    value_free(&step);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }

  Variable *var = vars_get(interp, name, 1);
  if (!var) {
    value_free(&start);
    value_free(&limit);
    value_free(&step);
    runtime_error(interp, "OUT OF MEMORY");
    return;
  }
  value_free(&var->value);
  var->value = value_number(start.number);

  if (!grow_array_capacity((void **)&interp->for_stack, sizeof(ForFrame), &interp->for_capacity,
                           interp->for_count + 1, 8)) {
    runtime_error(interp, "OUT OF MEMORY");
    value_free(&start);
    value_free(&limit);
    value_free(&step);
    return;
  }

  ForFrame *frame = &interp->for_stack[interp->for_count];
  frame->name = strdup(name);
  frame->limit = limit.number;
  frame->step = step.number;
  frame->immediate = !interp->in_program;
  frame->return_index = next_index;
  frame->body_offset = 0;
  frame->stop_at_else = 0;
  if (tz->current.type == TOK_COLON) {
    if (!frame->immediate) frame->return_index--;
    frame->body_offset = frame->immediate ? tz->pos : tz->cached_index;
    frame->stop_at_else = tz->stop_at_else;
  }
  if (frame->name) interp->for_count++;
  else runtime_error(interp, "OUT OF MEMORY");

  value_free(&start);
  value_free(&limit);
  value_free(&step);
}

static void execute_next(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  char name[128] = {0};
  if (tz->current.type == TOK_IDENT) {
    snprintf(name, sizeof(name), "%s", tz->current.text);
    tokenizer_next(tz);
  }
  if (interp->for_count == 0) {
    runtime_error(interp, "NEXT WITHOUT FOR");
    return;
  }
  ForFrame *frame = &interp->for_stack[interp->for_count - 1];
  if (frame->immediate != (interp->in_program == 0) ||
      (name[0] != '\0' && strcmp(frame->name, name) != 0)) {
    runtime_error(interp, "NEXT WITHOUT FOR");
    return;
  }
  Variable *var = vars_get(interp, frame->name, 0);
  if (!var || var->value.type != VAL_NUMBER) {
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  var->value.number += frame->step;
  int continue_loop = frame->step >= 0 ? (var->value.number <= frame->limit) : (var->value.number >= frame->limit);
  if (continue_loop) {
    if (tz->current.type != TOK_EOF && tz->current.type != TOK_COLON &&
        !(tz->stop_at_else && token_is(tz, TOK_IDENT, "ELSE"))) {
      runtime_error_at_token(interp, tz, "SYNTAX ERROR");
      return;
    }
    tz->repeat_loop = 1;
    *next_line_index = frame->return_index;
  } else {
    free(frame->name);
    interp->for_count--;
  }
}

static void execute_dim(Tokenizer *tz, BasicInterpreter *interp) {
  while (tz->current.type != TOK_EOF) {
    if (tz->current.type != TOK_IDENT) {
      runtime_error(interp, "SYNTAX ERROR");
      return;
    }
    char name[128];
    snprintf(name, sizeof(name), "%s", tz->current.text);
    tokenizer_next(tz);
    if (!token_is(tz, TOK_LPAREN, NULL)) {
      runtime_error(interp, "SYNTAX ERROR");
      return;
    }
    tokenizer_next(tz);
    Value size1_val = parse_expression(tz, interp);
    int size1 = value_to_int(interp, &size1_val);
    int has_second_dim = 0;
    int size2 = 0;

    if (token_is(tz, TOK_COMMA, NULL)) {
      tokenizer_next(tz);
      Value size2_val = parse_expression(tz, interp);
      has_second_dim = 1;
      size2 = value_to_int(interp, &size2_val);
      value_free(&size2_val);
    }

    if (!token_is(tz, TOK_RPAREN, NULL)) {
      value_free(&size1_val);
      runtime_error(interp, "SYNTAX ERROR");
      return;
    }
    tokenizer_next(tz);

    if (size1 < 0) size1 = 0;
    if (size2 < 0) size2 = 0;

    value_free(&size1_val);

    if (interp->error) return;

    size_t dim1 = (size_t)size1 + 1;
    size_t dim2 = has_second_dim ? (size_t)size2 + 1 : 0;
    if ((has_second_dim && dim1 > SIZE_MAX / dim2) ||
        (has_second_dim ? dim1 * dim2 : dim1) > SIZE_MAX / sizeof(Value)) {
      runtime_error(interp, "OUT OF MEMORY");
      return;
    }
    size_t size = has_second_dim ? dim1 * dim2 : dim1;
    int is_string = name[strlen(name) - 1] == '$';
    Value *values = (Value *)calloc(size, sizeof(Value));
    if (!values) {
      runtime_error(interp, "OUT OF MEMORY");
      return;
    }
    for (size_t i = 0; i < size; i++) {
      values[i] = is_string ? value_string("", 0) : value_number(0.0f);
      if (is_string && !values[i].string) {
        for (size_t j = 0; j < i; j++) value_free(&values[j]);
        free(values);
        runtime_error(interp, "OUT OF MEMORY");
        return;
      }
    }

    /* Publish only after every allocation succeeds, including a new entry. */
    Array *array = arrays_get(interp, name, 1, is_string);
    if (!array) {
      for (size_t i = 0; i < size; i++) value_free(&values[i]);
      free(values);
      runtime_error(interp, "OUT OF MEMORY");
      return;
    }
    for (size_t i = 0; i < array->size; i++) {
      value_free(&array->values[i]);
    }
    free(array->values);
    array->dim_count = has_second_dim ? 2 : 1;
    array->dim1 = dim1;
    array->dim2 = dim2;
    array->size = size;
    array->values = values;
    if (tz->current.type == TOK_COMMA) {
      tokenizer_next(tz);
      continue;
    }
    break;
  }
}

static void execute_read(Tokenizer *tz, BasicInterpreter *interp) {
  while (tz->current.type != TOK_EOF) {
    char name[128];
    int is_array = 0;
    int index1 = 0;
    int has_index2 = 0;
    int index2 = 0;
    if (!parse_variable_target(tz, interp, name, sizeof(name), &is_array, &index1, &has_index2, &index2)) {
      return;
    }
    if (interp->data.cursor >= interp->data.count) {
      runtime_error(interp, "OUT OF DATA");
      return;
    }
    Value value = value_copy(&interp->data.items[interp->data.cursor++]);
    if (!assign_target_value(interp, name, is_array, index1, has_index2, index2, &value,
                             "BAD SUBSCRIPT")) {
      return;
    }
    if (tz->current.type == TOK_COMMA) {
      tokenizer_next(tz);
      continue;
    }
    break;
  }
}

typedef void (*StatementKeywordHandler)(Tokenizer *tz, BasicInterpreter *interp,
                                       size_t *next_line_index);

typedef struct {
  const char *keyword;
  StatementKeywordHandler handler;
} StatementDispatchEntry;

static void handle_stmt_rem(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)interp;
  (void)next_line_index;
  tokenizer_next(tz);
  while (tz->current.type != TOK_EOF) {
    tokenizer_next(tz);
  }
}

static void handle_stmt_print(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  if (token_is(tz, TOK_OP, "@")) {
    tokenizer_next(tz);
    execute_print_at(tz, interp);
    return;
  }
  execute_print(tz, interp);
}

static void handle_stmt_cls(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_cls(interp);
}

static void handle_stmt_locate(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_locate(tz, interp);
}

static void handle_stmt_color(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_color(tz, interp);
}

static void handle_stmt_plot(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_plot(tz, interp);
}

static void handle_stmt_line(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_line(tz, interp);
}

static void handle_stmt_input(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_input(tz, interp);
}

static void handle_stmt_let(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_let(tz, interp);
}

static void handle_stmt_if(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  tokenizer_next(tz);
  execute_if(tz, interp, next_line_index);
}

static void handle_stmt_goto(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  tokenizer_next(tz);
  if (tz->current.type != TOK_NUMBER) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  int line_number = number_to_int(interp, tz->current.number);
  if (interp->error) return;
  tokenizer_next(tz);
  execute_goto(interp, next_line_index, line_number);
}

static void handle_stmt_gosub(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  tokenizer_next(tz);
  if (tz->current.type != TOK_NUMBER) {
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  int line_number = number_to_int(interp, tz->current.number);
  if (interp->error) return;
  tokenizer_next(tz);
  if (!gosub_push(interp, *next_line_index)) {
    return;
  }
  execute_goto(interp, next_line_index, line_number);
}

static void handle_stmt_on(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  tokenizer_next(tz);
  execute_on(tz, interp, next_line_index);
}

static void handle_stmt_def(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_def(tz, interp);
}

static void handle_stmt_return(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  tokenizer_next(tz);
  if (interp->gosub_count == 0) {
    runtime_error(interp, "RETURN WITHOUT GOSUB");
    return;
  }
  *next_line_index = interp->gosub_stack[--interp->gosub_count].return_index;
}

static void handle_stmt_for(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  tokenizer_next(tz);
  execute_for(tz, interp, *next_line_index);
}

static void handle_stmt_next(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  tokenizer_next(tz);
  execute_next(tz, interp, next_line_index);
}

static void handle_stmt_dim(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_dim(tz, interp);
}

static void handle_stmt_read(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  execute_read(tz, interp);
}

static void handle_stmt_data(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  if (interp->in_program) {
    parse_data_discard(tz, interp);
  } else {
    parse_data_statement(tz, interp, &interp->data);
  }
}

static void handle_stmt_restore(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  interp->data.cursor = 0;
}

static void handle_stmt_run(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  if (!require_direct_mode(interp)) {
    return;
  }
  (void)next_line_index;
  tokenizer_next(tz);
  basic_run(interp);
}

static void handle_stmt_cont(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  if (!require_direct_mode(interp)) {
    return;
  }
  (void)next_line_index;
  tokenizer_next(tz);
  basic_continue(interp);
}

static void handle_stmt_tron(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  interp->trace_enabled = 1;
}

static void handle_stmt_troff(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  interp->trace_enabled = 0;
}

static void handle_stmt_randomize(Tokenizer *tz, BasicInterpreter *interp,
                                  size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  if (tz->current.type == TOK_EOF || tz->current.type == TOK_COLON) {
    basic_randomize(interp, 0, 0.0f);
    return;
  }
  Value seed = parse_expression(tz, interp);
  if (interp->error) {
    value_free(&seed);
    return;
  }
  if (seed.type != VAL_NUMBER) {
    value_free(&seed);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  basic_randomize(interp, 1, seed.number);
  value_free(&seed);
}

static void handle_stmt_list(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  if (tz->current.type == TOK_EOF) {
    basic_list(interp);
    return;
  }

  int has_start = 0;
  int has_end = 0;
  int start_line = 0;
  int end_line = 0;
  if (!parse_line_range(tz, interp, 1, &has_start, &start_line, &has_end, &end_line)) {
    return;
  }
  basic_list_filtered(interp, has_start, start_line, has_end, end_line);
}

static void handle_stmt_renum(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  if (!require_direct_mode(interp)) {
    return;
  }
  (void)next_line_index;
  int start_line = 10;
  int step = 10;
  tokenizer_next(tz);
  if (tz->current.type != TOK_EOF) {
    Value start_val = parse_expression(tz, interp);
    if (interp->error) {
      value_free(&start_val);
      return;
    }
    if (start_val.type != VAL_NUMBER) {
      value_free(&start_val);
      runtime_error(interp, "TYPE MISMATCH");
      return;
    }
    start_line = value_to_int(interp, &start_val);
    value_free(&start_val);
    if (interp->error) return;

    if (token_is(tz, TOK_COMMA, NULL)) {
      Value step_val;
      tokenizer_next(tz);
      step_val = parse_expression(tz, interp);
      if (interp->error) {
        value_free(&step_val);
        return;
      }
      if (step_val.type != VAL_NUMBER) {
        value_free(&step_val);
        runtime_error(interp, "TYPE MISMATCH");
        return;
      }
      step = value_to_int(interp, &step_val);
      value_free(&step_val);
      if (interp->error) return;
    }

    if (tz->current.type != TOK_EOF) {
      runtime_error(interp, "SYNTAX ERROR");
      return;
    }
  }

  basic_renum(interp, start_line, step);
}

static void handle_stmt_delete(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  if (!require_direct_mode(interp)) {
    return;
  }
  (void)next_line_index;
  tokenizer_next(tz);
  int has_start = 0;
  int has_end = 0;
  int start_line = 0;
  int end_line = 0;
  if (!parse_line_range(tz, interp, 1, &has_start, &start_line, &has_end, &end_line)) {
    return;
  }
  basic_delete_filtered(interp, has_start, start_line, has_end, end_line);
}

static void handle_stmt_find(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  Value pattern = parse_expression(tz, interp);
  if (interp->error) {
    value_free(&pattern);
    return;
  }
  if (pattern.type != VAL_STRING) {
    value_free(&pattern);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  if (tz->current.type != TOK_EOF) {
    value_free(&pattern);
    runtime_error(interp, "SYNTAX ERROR");
    return;
  }
  basic_find_text(interp, pattern.string ? pattern.string : "");
  value_free(&pattern);
}

static void handle_stmt_new(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  if (!require_direct_mode(interp)) {
    return;
  }
  (void)next_line_index;
  tokenizer_next(tz);
  basic_new(interp);
}

static void handle_stmt_end(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  interp->can_continue = 0;
  interp->stop = 1;
}

static void handle_stmt_stop(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  tokenizer_next(tz);
  interp->can_continue = 1;
  interp->continue_index = *next_line_index;
  interp->stop = 1;
}

static void handle_stmt_load(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  if (!require_direct_mode(interp)) {
    return;
  }
  (void)next_line_index;
  tokenizer_next(tz);
  Value path_val = parse_expression(tz, interp);
  if (path_val.type != VAL_STRING) {
    value_free(&path_val);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  basic_load_file(interp, path_val.string, 1);
  value_free(&path_val);
}

static void handle_stmt_merge(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  if (!require_direct_mode(interp)) {
    return;
  }
  (void)next_line_index;
  tokenizer_next(tz);
  Value path_val = parse_expression(tz, interp);
  if (path_val.type != VAL_STRING) {
    value_free(&path_val);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  basic_load_file(interp, path_val.string, 0);
  value_free(&path_val);
}

static void handle_stmt_save(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  (void)next_line_index;
  tokenizer_next(tz);
  Value path_val = parse_expression(tz, interp);
  if (path_val.type != VAL_STRING) {
    value_free(&path_val);
    runtime_error(interp, "TYPE MISMATCH");
    return;
  }
  basic_save_file(interp, path_val.string);
  value_free(&path_val);
}

static const StatementDispatchEntry STATEMENT_DISPATCH_TABLE[] = {
    {"REM", handle_stmt_rem},         {"PRINT", handle_stmt_print},
    {"CLS", handle_stmt_cls},         {"LOCATE", handle_stmt_locate},
    {"COLOR", handle_stmt_color},     {"PLOT", handle_stmt_plot},
    {"LINE", handle_stmt_line},       {"INPUT", handle_stmt_input},
    {"LET", handle_stmt_let},         {"IF", handle_stmt_if},
    {"GOTO", handle_stmt_goto},       {"GOSUB", handle_stmt_gosub},
    {"ON", handle_stmt_on},           {"DEF", handle_stmt_def},
    {"RETURN", handle_stmt_return},   {"FOR", handle_stmt_for},
    {"NEXT", handle_stmt_next},       {"DIM", handle_stmt_dim},
    {"READ", handle_stmt_read},       {"DATA", handle_stmt_data},
    {"RESTORE", handle_stmt_restore}, {"RUN", handle_stmt_run},
    {"CONT", handle_stmt_cont},       {"TRON", handle_stmt_tron},
    {"TROFF", handle_stmt_troff},     {"RANDOMIZE", handle_stmt_randomize},
    {"LIST", handle_stmt_list},       {"RENUM", handle_stmt_renum},
    {"DELETE", handle_stmt_delete},   {"FIND", handle_stmt_find},
    {"NEW", handle_stmt_new},         {"END", handle_stmt_end},
    {"STOP", handle_stmt_stop},       {"LOAD", handle_stmt_load},
    {"MERGE", handle_stmt_merge},     {"SAVE", handle_stmt_save},
};

static StatementKeywordHandler find_statement_keyword_handler(const char *keyword) {
  for (size_t i = 0; i < sizeof(STATEMENT_DISPATCH_TABLE) / sizeof(STATEMENT_DISPATCH_TABLE[0]);
       i++) {
    if (strcmp(STATEMENT_DISPATCH_TABLE[i].keyword, keyword) == 0) {
      return STATEMENT_DISPATCH_TABLE[i].handler;
    }
  }
  return NULL;
}

static void execute_statement(Tokenizer *tz, BasicInterpreter *interp, size_t *next_line_index) {
  if (tz->current.type == TOK_EOF) {
    return;
  }

  if (tz->current.type == TOK_IDENT) {
    StatementKeywordHandler handler = find_statement_keyword_handler(tz->current.text);
    if (handler) {
      handler(tz, interp, next_line_index);
      return;
    }

    execute_let(tz, interp);
    return;
  }

  runtime_error(interp, "SYNTAX ERROR");
}

static void collect_data(BasicInterpreter *interp) {
  data_list_free(&interp->data);
  for (size_t i = 0; i < interp->program.count; i++) {
    Tokenizer tz;
    tokenizer_init_cached(&tz, interp->program.lines[i].text,
                          interp->program.lines[i].tokens,
                          interp->program.lines[i].token_count);
    tokenizer_next(&tz);
    while (tz.current.type != TOK_EOF) {
      if (token_is(&tz, TOK_IDENT, "REM")) {
        break;
      }
      if (token_is(&tz, TOK_IDENT, "DATA")) {
        tokenizer_next(&tz);
        parse_data_statement(&tz, interp, &interp->data);
        break;
      }
      if (tz.current.type == TOK_COLON) {
        tokenizer_next(&tz);
        continue;
      }
      tokenizer_next(&tz);
    }
  }
}

BasicInterpreter *basic_create(void) {
  BasicInterpreter *interp = (BasicInterpreter *)calloc(1, sizeof(BasicInterpreter));
  if (!interp) {
    return NULL;
  }
  interp->terminal = basic_terminal_create_stdio();
  if (!interp->terminal) {
    free(interp);
    return NULL;
  }
  interp->screen = basic_screen_create(80, 25);
  if (!interp->screen) {
    basic_terminal_destroy(interp->terminal);
    free(interp);
    return NULL;
  }
  program_init(&interp->program);
  interp->vars = NULL;
  interp->arrays = NULL;
  interp->for_stack = NULL;
  interp->gosub_stack = NULL;
  interp->functions = NULL;
  interp->data.items = NULL;
  interp->data.count = 0;
  interp->data.capacity = 0;
  interp->data.cursor = 0;
  const char *error_context = getenv("BASIC_ERROR_CONTEXT");
  interp->error_context_enabled = (error_context && error_context[0] != '\0' && strcmp(error_context, "0") != 0);
  return interp;
}

void basic_destroy(BasicInterpreter *interp) {
  if (!interp) {
    return;
  }
  program_free(&interp->program);
  vars_free(interp);
  arrays_free(interp);
  functions_free(interp);
  for_stack_free(interp);
  gosub_stack_free(interp);
  data_list_free(&interp->data);
  basic_screen_destroy(interp->screen);
  basic_terminal_destroy(interp->terminal);
  free(interp);
}

void basic_list(BasicInterpreter *interp) {
  basic_list_filtered(interp, 0, 0, 0, 0);
}

static void basic_list_filtered(BasicInterpreter *interp, int has_start, int start_line, int has_end, int end_line) {
  for (size_t i = 0; i < interp->program.count; i++) {
    int line_number = interp->program.lines[i].number;
    if (has_start && line_number < start_line) {
      continue;
    }
    if (has_end && line_number > end_line) {
      continue;
    }
    basic_terminal_printf(interp->terminal, "%d %s\n", interp->program.lines[i].number, interp->program.lines[i].text);
  }
  basic_terminal_flush(interp->terminal);
}

static void basic_delete_filtered(BasicInterpreter *interp, int has_start, int start_line, int has_end, int end_line) {
  invalidate_program_state(interp);
  size_t i = 0;
  while (i < interp->program.count) {
    int line_number = interp->program.lines[i].number;
    if (has_start && line_number < start_line) {
      i++;
      continue;
    }
    if (has_end && line_number > end_line) {
      i++;
      continue;
    }
    program_delete_line(&interp->program, i);
  }
}

static int line_contains_text_case_insensitive(const char *line, const char *needle) {
  size_t needle_len = strlen(needle);
  if (needle_len == 0) {
    return 1;
  }

  for (size_t i = 0; line[i] != '\0'; i++) {
    size_t j = 0;
    while (needle[j] != '\0' && line[i + j] != '\0' &&
           toupper((unsigned char)line[i + j]) == toupper((unsigned char)needle[j])) {
      j++;
    }
    if (j == needle_len) {
      return 1;
    }
  }

  return 0;
}

static void basic_find_text(BasicInterpreter *interp, const char *needle) {
  for (size_t i = 0; i < interp->program.count; i++) {
    ProgramLine *line = &interp->program.lines[i];
    if (line_contains_text_case_insensitive(line->text, needle)) {
      basic_terminal_printf(interp->terminal, "%d %s\n", line->number, line->text);
    }
  }
  basic_terminal_flush(interp->terminal);
}

void basic_new(BasicInterpreter *interp) {
  invalidate_program_state(interp);
  program_free(&interp->program);
  program_init(&interp->program);
  vars_free(interp);
  arrays_free(interp);
  functions_free(interp);
  interp->key_line_pos = 0;
  interp->key_line_len = 0;
}

enum {
  BASIC_PROGRAM_MAX_LINE_LENGTH = 255
};

static void basic_load_parse_error(BasicInterpreter *interp,
                                  const char *path,
                                  size_t file_line,
                                  const char *reason) {
  char message[128];
  if (snprintf(message, sizeof(message), "LOAD ERROR IN \"%s\" LINE %zu: %s",
               path, file_line, reason) < 0) {
    runtime_error(interp, "LOAD ERROR");
  } else {
    runtime_error(interp, message);
  }
  print_error(interp);
  interp->error = 0;
}

static void basic_load_discard_until_newline(FILE *file) {
  int ch;
  while ((ch = fgetc(file)) != EOF) {
    if (ch == '\n') {
      break;
    }
  }
}

static void basic_report_line_too_long(BasicInterpreter *interp) {
  runtime_error(interp, "LINE TOO LONG");
  print_error(interp);
  interp->error = 0;
}

int basic_load_file(BasicInterpreter *interp, const char *path, int replace_program) {
  FILE *file = fopen(path, "r");
  if (!file) {
    runtime_error(interp, "FILE NOT FOUND");
    print_error(interp);
    interp->error = 0;
    return 0;
  }

  Program pending_program;
  Program *target = &interp->program;
  int using_pending = 0;
  if (replace_program) {
    program_init(&pending_program);
    target = &pending_program;
    using_pending = 1;
  }

  char line[1024];
  size_t file_line = 0;
  while (fgets(line, sizeof(line), file)) {
    file_line++;

    size_t line_len = strlen(line);
    int has_newline = line_len > 0 && line[line_len - 1] == '\n';
    if (!has_newline && !feof(file)) {
      basic_load_discard_until_newline(file);
      fclose(file);
      if (using_pending) {
        program_free(&pending_program);
      }
      basic_load_parse_error(interp, path, file_line, "LINE TOO LONG");
      return 0;
    }
    if (has_newline) {
      line[--line_len] = '\0';
    }
    if (line_len > BASIC_PROGRAM_MAX_LINE_LENGTH) {
      fclose(file);
      if (using_pending) {
        program_free(&pending_program);
      }
      basic_load_parse_error(interp, path, file_line, "LINE TOO LONG");
      return 0;
    }
    if (line_len > 0 && line[line_len - 1] == '\r') {
      line[--line_len] = '\0';
    }

    char *cursor = line;
    while (isspace((unsigned char)*cursor)) cursor++;
    if (*cursor == '\0') {
      continue;
    }
    if (!isdigit((unsigned char)*cursor)) {
      fclose(file);
      if (using_pending) {
        program_free(&pending_program);
      }
      basic_load_parse_error(interp, path, file_line, "MISSING LINE NUMBER");
      return 0;
    }
    int number;
    if (!source_line_number(&cursor, &number)) {
      fclose(file);
      if (using_pending) program_free(&pending_program);
      basic_load_parse_error(interp, path, file_line, "ILLEGAL QUANTITY");
      return 0;
    }
    while (isspace((unsigned char)*cursor)) cursor++;
    if (!program_set_line(target, number, cursor)) {
      fclose(file);
      if (using_pending) {
        program_free(&pending_program);
      }
      basic_load_parse_error(interp, path, file_line, "SYNTAX ERROR");
      return 0;
    }
    if (!using_pending) {
      invalidate_program_state(interp);
    }
  }
  fclose(file);

  if (using_pending) {
    basic_new(interp);
    interp->program = pending_program;
  } else {
    /* Even an empty successful MERGE is an accepted edit command. */
    invalidate_program_state(interp);
  }

  return 1;
}

static int basic_save_file(BasicInterpreter *interp, const char *path) {
  FILE *file = fopen(path, "w");
  if (!file) {
    runtime_error(interp, "FILE ERROR");
    print_error(interp);
    interp->error = 0;
    return 0;
  }

  for (size_t i = 0; i < interp->program.count; i++) {
    if (fprintf(file, "%d %s\n", interp->program.lines[i].number, interp->program.lines[i].text) < 0) {
      fclose(file);
      runtime_error(interp, "FILE ERROR");
      print_error(interp);
      interp->error = 0;
      return 0;
    }
  }

  if (fclose(file) != 0) {
    runtime_error(interp, "FILE ERROR");
    print_error(interp);
    interp->error = 0;
    return 0;
  }
  return 1;
}

static void run_from_index(BasicInterpreter *interp, size_t index) {
  interp->in_program = 1;
  interp->stop = 0;
  interp->error = 0;
  interp->error_msg[0] = '\0';
  int repeating = 0;
  while (index < interp->program.count && !interp->stop) {
    ProgramLine *line = &interp->program.lines[index];
    interp->current_line_number = line->number;
    if (interp->trace_enabled) {
      basic_terminal_printf(interp->terminal, "TRACE %d\n", line->number);
    }
    size_t next_index = index + 1;
    Tokenizer tz;
    tokenizer_init_cached(&tz, line->text, line->tokens, line->token_count);
    if (repeating) {
      ForFrame *frame = &interp->for_stack[interp->for_count - 1];
      tz.cached_index = frame->body_offset;
      tz.stop_at_else = frame->stop_at_else;
    }
    tokenizer_next(&tz);
    execute_statement_list(&tz, interp, &next_index);
    repeating = tz.repeat_loop;
    if (interp->error) {
      print_error(interp);
      interp->error = 0;
      interp->can_continue = 0;
      break;
    }
    index = next_index;
  }
  int stopped = interp->stop;
  interp->in_program = 0;
  if (!stopped) {
    interp->can_continue = 0;
  }
  interp->stop = 0;
}

void basic_run(BasicInterpreter *interp) {
  reset_runtime(interp, 1);
  collect_data(interp);
  run_from_index(interp, 0);
}

static void basic_continue(BasicInterpreter *interp) {
  if (!interp->can_continue) {
    runtime_error(interp, "CAN'T CONTINUE");
    return;
  }
  size_t index = interp->continue_index;
  interp->can_continue = 0;
  run_from_index(interp, index);
}

static void execute_immediate(BasicInterpreter *interp, const char *input) {
  Tokenizer tz;
  tokenizer_init(&tz, input);
  tokenizer_next(&tz);
  size_t next_index = 0;
  interp->in_program = 0;
  for (;;) {
    execute_statement_list(&tz, interp, &next_index);
    if (!tz.repeat_loop || interp->error) break;
    ForFrame *frame = &interp->for_stack[interp->for_count - 1];
    tz.pos = frame->body_offset;
    tz.stop_at_else = frame->stop_at_else;
    tz.repeat_loop = 0;
    tokenizer_next(&tz);
  }
  /* Immediate offsets are valid only for this input buffer. */
  while (interp->for_count && interp->for_stack[interp->for_count - 1].immediate) {
    free(interp->for_stack[--interp->for_count].name);
  }
  if (interp->error) {
    print_error(interp);
    interp->error = 0;
  }
}

static void basic_repl_discard_until_newline(BasicInterpreter *interp) {
  char discard[256];
  while (basic_terminal_read_line(interp->terminal, discard, sizeof(discard))) {
    if (strchr(discard, '\n') != NULL) {
      break;
    }
  }
}

void basic_repl(BasicInterpreter *interp) {
  char line[1024];
  while (basic_terminal_read_line(interp->terminal, line, sizeof(line))) {
    size_t line_len = strlen(line);
    int has_newline = line_len > 0 && line[line_len - 1] == '\n';
    if (!has_newline && line_len == sizeof(line) - 1) {
      basic_repl_discard_until_newline(interp);
      basic_report_line_too_long(interp);
      continue;
    }
    if (has_newline) {
      line[--line_len] = '\0';
    }
    char *cursor = line;
    while (isspace((unsigned char)*cursor)) cursor++;
    if (*cursor == '\0') {
      continue;
    }
    if (isdigit((unsigned char)*cursor)) {
      if (line_len > BASIC_PROGRAM_MAX_LINE_LENGTH) {
        basic_report_line_too_long(interp);
        continue;
      }
      int number;
      if (!source_line_number(&cursor, &number)) {
        runtime_error(interp, "ILLEGAL QUANTITY");
        print_error(interp);
        interp->error = 0;
        continue;
      }
      while (isspace((unsigned char)*cursor)) cursor++;
      if (!program_set_line(&interp->program, number, cursor)) {
        runtime_error(interp, "SYNTAX ERROR");
        print_error(interp);
        interp->error = 0;
      } else {
        invalidate_program_state(interp);
      }
    } else {
      execute_immediate(interp, cursor);
    }
  }
}
