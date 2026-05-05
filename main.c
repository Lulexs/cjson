#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint64_t safe_read_file_4K(const char *filename, char **buffer) {
    FILE *json_file = fopen(filename, "r");

    if (json_file == NULL) {
        perror("Failed to open file");
        exit(-1);
    }

    *buffer = malloc(sizeof(char) * 4096);
    uint64_t read = fread(*buffer, sizeof(char), 4096, json_file);
    (*buffer)[read] = '\0';

    fclose(json_file);
    return read;
}

typedef enum jtype {
    STRING,
    NUMBER,
    OBJECT,
    ARRAY,
    BOOLEAN,
    NULL_VALLUE
} jtype;
typedef struct jnode {
    jtype type;
    struct jnode *chld; // children
    struct jnode *sbl;  // sibling
    char *fname;        // field name
    char *svalue;       // field value, for string
    int64_t nvalue;     // field value for number n boolean
} jnode;

jnode *parse_json(char *json, uint64_t len);
void print_json(jnode *root);

int main() {
    char *json = NULL;
    uint64_t len = safe_read_file_4K("./jsons/simple_string_json1.json", &json);
    // printf("%s", json);
    jnode *root = parse_json(json, len);
    if (root == NULL) {
        return 0;
    }

    print_json(root);
    return 0;
}

typedef enum parser_state {
    BEGIN,
    OBJ_BEGIN,
    ENTRY_BEGIN,
    KEY_BEGIN,
    KEY_FORMING,
    KEY_FORMED,
    STR_VALUE_FORMING,
    STR_VALUE_FORMED,
    NUM_VALUE_FORMING
} parser_state;

typedef struct parser_data {
    parser_state pstate;
    jnode *curnode;
    char *curstr;
    uint64_t ccurstr;
    uint64_t capcurstr;
    int64_t numval;
} parser_data;

int8_t _handle_open_bracket(parser_data *pdata);
int8_t _handle_quotes(parser_data *pdata);
int8_t _handle_alphanum(parser_data *pdata, char alphanum);
int8_t _handle_colon(parser_data *pdata);
int8_t _handle_closed_bracket(parser_data *pdata);
int8_t _handle_comma(parser_data *pdata);
int8_t _handle_whitespace(parser_data *pdata, char whitespace);
int8_t _handle_other(parser_data *pdata, char other);

jnode *parse_json(char *json, uint64_t len) {
    if (json == NULL) {
        perror("Json parameter cannot be null");
        exit(-1);
    }

    jnode *rnode = malloc(sizeof(jnode));
    jnode *firstchild = malloc(sizeof(jnode));
    rnode->chld = firstchild;

    parser_data *pdata = malloc(sizeof(parser_data));
    pdata->pstate = BEGIN;
    pdata->curnode = firstchild;
    pdata->ccurstr = 0;
    pdata->capcurstr = 8;
    pdata->curstr = malloc(sizeof(char) * pdata->capcurstr);

    for (uint64_t i = 0; i < len; i++) {
        switch (json[i]) {
        case ' ':
        case '\n':
        case '\t':
        case '\r':
            if (_handle_whitespace(pdata, json[i]) != 0) {
                return NULL;
            }
            continue;
        case '{':
            if (_handle_open_bracket(pdata) != 0) {
                return NULL;
            }
            continue;
        case '}':
            if (_handle_closed_bracket(pdata) != 0) {
                return NULL;
            }
            continue;
        case '"':
            if (_handle_quotes(pdata) != 0) {
                return NULL;
            }
            continue;
        case ':':
            if (_handle_colon(pdata) != 0) {
                return NULL;
            }
            continue;
        case ',':
            if (_handle_comma(pdata) != 0) {
                return NULL;
            }
            continue;
        default:
            if (isalpha(json[i]) || isdigit(json[i])) {
                if (_handle_alphanum(pdata, json[i]) != 0) {
                    return NULL;
                }
            } else {
                if (_handle_other(pdata, json[i]) != 0) {
                    return NULL;
                }
            }
            continue;
        }
    }
    return rnode;
}

void finalize_string_entry(parser_data *pdata) {
    pdata->curnode->svalue = malloc((pdata->ccurstr + 1) * sizeof(char));
    memcpy(pdata->curnode->svalue, pdata->curstr,
           pdata->ccurstr * sizeof(char));
    pdata->curnode->svalue[pdata->ccurstr++] = '\0';
    pdata->curnode->type = STRING;
    pdata->ccurstr = 0;
}

void finalize_int_entry(parser_data *pdata) {
    pdata->curnode->nvalue = pdata->numval;
    pdata->curnode->type = NUMBER;
    pdata->numval = 0;
}

int8_t _handle_whitespace(parser_data *pdata, char whitespace) {
    if (pdata->pstate == KEY_BEGIN || pdata->pstate == KEY_FORMING ||
        pdata->pstate == NUM_VALUE_FORMING) {
        perror("Unexpected whitespace char");
        return -1;
    } else if (whitespace == '\n' && pdata->pstate == STR_VALUE_FORMING) {
        perror("Unexpected whitespace char");
        return -1;
    } else if (pdata->pstate == STR_VALUE_FORMING) {
        if (pdata->ccurstr == pdata->capcurstr) {
            pdata->capcurstr *= 2;
            pdata->curstr = realloc(pdata->curstr, pdata->capcurstr);
        }
        pdata->curstr[pdata->ccurstr++] = whitespace;
        return 0;
    }
    return 0;
}

int8_t _handle_other(parser_data *pdata, char other) {
    if (pdata->pstate == KEY_FORMED && other == '-') {
        pdata->pstate = NUM_VALUE_FORMING;
        pdata->numval = -1;
        return 0;
    }
    perror("Unexpected char");
    return -1;
}

int8_t _handle_colon(parser_data *pdata) {
    if (pdata->pstate == KEY_FORMED) {
        pdata->curnode->fname = malloc((pdata->ccurstr + 1) * sizeof(char));
        memcpy(pdata->curnode->fname, pdata->curstr,
               pdata->ccurstr * sizeof(char));
        pdata->curnode->fname[pdata->ccurstr++] = '\0';
        pdata->ccurstr = 0;
        return 0;
    }
    perror("Unexpected colon :");
    return -1;
}

int8_t _handle_alphanum(parser_data *pdata, char alphanum) {
    if (pdata->pstate == KEY_BEGIN && isalpha(alphanum)) {
        pdata->pstate = KEY_FORMING;
        pdata->curstr[pdata->ccurstr++] = alphanum;
        return 0;
    } else if (pdata->pstate == KEY_FORMING ||
               pdata->pstate == STR_VALUE_FORMING) {
        if (pdata->ccurstr == pdata->capcurstr) {
            pdata->capcurstr *= 2;
            pdata->curstr = realloc(pdata->curstr, pdata->capcurstr);
        }
        pdata->curstr[pdata->ccurstr++] = alphanum;
        return 0;
    } else if (pdata->pstate == KEY_FORMED) {
        pdata->pstate = NUM_VALUE_FORMING;
        pdata->numval *= 10;
        pdata->numval += alphanum - '0';
        return 0;
    } else if (pdata->pstate == NUM_VALUE_FORMING) {
        int64_t sign = 1;
        if (pdata->numval < 0) {
            sign = -1;
        }
        pdata->numval = sign * (labs(pdata->numval) * 10 + alphanum - '0');
        return 0;
    }
    perror("Key cannot begin with non-alpha character");
    return -1;
}

int8_t _handle_quotes(parser_data *pdata) {
    if (pdata->pstate == OBJ_BEGIN || pdata->pstate == ENTRY_BEGIN) {
        pdata->pstate = KEY_BEGIN;
        return 0;
    } else if (pdata->pstate == KEY_FORMING) {
        pdata->pstate = KEY_FORMED;
        return 0;
    } else if (pdata->pstate == KEY_FORMED) {
        pdata->pstate = STR_VALUE_FORMING;
        return 0;
    } else if (pdata->pstate == STR_VALUE_FORMING) {
        pdata->pstate = STR_VALUE_FORMED;
        return 0;
    }
    perror("Unexpected character '\"'");
    return -1;
}

int8_t _handle_open_bracket(parser_data *pdata) {
    if (pdata->pstate == BEGIN) {
        pdata->pstate = OBJ_BEGIN;
        return 0;
    }
    perror("Unexpected character '{'");
    return -1;
}

int8_t _handle_closed_bracket(parser_data *pdata) {
    if (pdata->pstate == STR_VALUE_FORMED) {
        finalize_string_entry(pdata);
        return 0;
    } else if (pdata->pstate == NUM_VALUE_FORMING) {
        finalize_int_entry(pdata);
        return 0;
    }
    perror("Unexpected character '}'");
    return -1;
}

int8_t _handle_comma(parser_data *pdata) {
    if (pdata->pstate == STR_VALUE_FORMED) {
        finalize_string_entry(pdata);
        pdata->curnode->sbl = malloc(sizeof(jnode));
        pdata->curnode = pdata->curnode->sbl;
        pdata->pstate = ENTRY_BEGIN;
        return 0;
    } else if (pdata->pstate == NUM_VALUE_FORMING) {
        finalize_int_entry(pdata);
        pdata->curnode->sbl = malloc(sizeof(jnode));
        pdata->curnode = pdata->curnode->sbl;
        pdata->pstate = ENTRY_BEGIN;
        return 0;
    }
    perror("Unexpected character ','");
    return -1;
}

void print_entry(jnode *root, int ident) {
    for (int i = 0; i < ident; i++) {
        printf(" ");
    }
    printf("\"%s\": ", root->fname);
    switch (root->type) {
    case STRING:
        printf("\"%s\"", root->svalue);
        break;
    case NUMBER:
        printf("%ld", root->nvalue);
        break;
    default:
        break;
    }
    if (root->sbl != NULL) {
        printf(",");
    }
    printf("\n");
}

void print_json(jnode *root) {
    printf("{\n");
    int ident = 2;

    for (jnode *child = root->chld; child != NULL; child = child->sbl) {
        print_entry(child, ident);
    }
    printf("}\n");
}
