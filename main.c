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
    struct jnode *nxt;  // sibling ptr
    struct jnode *chld; // children
    int32_t ccnt;       // children count
    char *fname;        // field name
    char *value;        // field value, for string, number, boolean, NULL
} jnode;

jnode *parse_json(char *json, uint64_t len);

int main() {
    char *json = NULL;
    uint64_t len = safe_read_file_4K("./jsons/simple_string_json1.json", &json);
    // printf("%s", json);
    jnode *root = parse_json(json, len);

    printf("%s = %s\n", root->fname, root->value);
    return 0;
}

typedef enum parser_state {
    BEGIN,
    OBJ_BEGIN,
    KEY_BEGIN,
    KEY_FORMING,
    KEY_FORMED,
    STR_VALUE_FORMING,
    STR_VALUE_FORMED
} parser_state;

typedef struct parser_data {
    parser_state pstate;
    jnode *root;
    char *curstr;
    uint64_t ccurstr;
    uint64_t capcurstr;
} parser_data;

int8_t _handle_open_bracket(parser_data *pdata);
int8_t _handle_quotes(parser_data *pdata);
int8_t _handle_alphanum(parser_data *pdata, char alphanum);
int8_t _handle_colon(parser_data *pdata);
int8_t _handle_closed_bracket(parser_data *pdata);

jnode *parse_json(char *json, uint64_t len) {
    if (json == NULL) {
        perror("Json parameter cannot be null");
        exit(-1);
    }

    parser_data *pdata = malloc(sizeof(parser_data));
    pdata->pstate = BEGIN;
    pdata->root = malloc(sizeof(jnode));
    pdata->ccurstr = 0;
    pdata->capcurstr = 8;
    pdata->curstr = malloc(sizeof(char) * pdata->capcurstr);

    for (uint64_t i = 0; i < len; i++) {
        switch (json[i]) {
        case ' ':
        case '\n':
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
        default:
            if ((isalpha(json[i]) || isdigit(json[i])) &&
                _handle_alphanum(pdata, json[i]) != 0) {
                return NULL;
            }
            continue;
            printf("%c", json[i]);
        }
    }
    return pdata->root;
}

int8_t _handle_colon(parser_data *pdata) {
    if (pdata->pstate == KEY_FORMED) {
        pdata->root->fname = malloc((pdata->ccurstr + 1) * sizeof(char));
        memcpy(pdata->root->fname, pdata->curstr,
               pdata->ccurstr * sizeof(char));
        pdata->root->fname[pdata->ccurstr++] = '\0';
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
    }
    perror("Key cannot begin with non-alpha character");
    return -1;
}

int8_t _handle_quotes(parser_data *pdata) {
    if (pdata->pstate == OBJ_BEGIN) {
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
        pdata->root->value = malloc((pdata->ccurstr + 1) * sizeof(char));
        memcpy(pdata->root->value, pdata->curstr,
               pdata->ccurstr * sizeof(char));
        pdata->root->value[pdata->ccurstr++] = '\0';
        pdata->root->type = STRING;
        pdata->ccurstr = 0;

        return 0;
    }
    perror("Unexpected character '}'");
    return -1;
}
