#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#include "variables.h"

// глобальная переменная окружения (определена где-то в main или context.c)
extern char **environ;
LocalVar *local_vars = NULL;

/* Инициализация локальных переменных через копию environ */
void locals_init(void)
{
    for (int i = 0; environ[i]; i++)
    {
        char *eq = strchr(environ[i], '=');
        if (!eq) continue;

        size_t key_len = eq - environ[i];
        char key[256];
        if (key_len >= sizeof(key)) continue;

        strncpy(key, environ[i], key_len);
        key[key_len] = '\0';

        LocalVar *var = malloc(sizeof(LocalVar));
        var->key = strdup(key);
        var->value = strdup(eq + 1);
        var->next = local_vars;
        local_vars = var;
    }
}

/* Получение локальной переменной */
const char *local_get(const char *key)
{
    for (LocalVar *v = local_vars; v; v = v->next)
    {
        if (strcmp(v->key, key) == 0)
            return v->value;
    }
    return NULL;
}

int local_unset(const char *key)
{
    if (!key) return -1;

    LocalVar **pp = &local_vars;
    while (*pp)
    {
        if (strcmp((*pp)->key, key) == 0)
        {
            LocalVar *tmp = *pp;
            *pp = tmp->next;  // исключаем из списка
            free(tmp->key);
            free(tmp->value);
            free(tmp);
            return 0; // успешно удалено
        }
        pp = &(*pp)->next;
    }
    return -1; // переменная не найдена
}

/* Установка локальной переменной */
int local_set(const char *key, const char *value)
{
    local_unset(key);

    for (LocalVar *v = local_vars; v; v = v->next)
    {
        if (strcmp(v->key, key) == 0)
        {
            free(v->value);
            v->value = strdup(value);
            return 0;
        }
    }

    LocalVar *v = malloc(sizeof(LocalVar));
    v->key = strdup(key);
    v->value = strdup(value);
    v->next = local_vars;
    local_vars = v;
    return 0;
}

/* Очистка локальных переменных */
void locals_free(void)
{
    LocalVar *v = local_vars;
    while (v)
    {
        LocalVar *tmp = v;
        v = v->next;
        free(tmp->key);
        free(tmp->value);
        free(tmp);
    }
    local_vars = NULL;
}

// -----------------------------
// Вспомогательная функция: расширяет массив переменных окружения
// -----------------------------
static int ensure_env_capacity(void)
{
    // Если текущий размер массива достаточен — ничего не делаем
    if (g_ctx.env_count < g_ctx.env_capacity)
        return 0;

    // Увеличиваем емкость массива в 2 раза (или ставим 16, если пустой)
    int new_cap = g_ctx.env_capacity == 0 ? 16 : g_ctx.env_capacity * 2;

    char **new_env = realloc(g_ctx.env, new_cap * sizeof(char *));
    if (!new_env)
        return -1;  // ошибка выделения памяти

    g_ctx.env = new_env;
    g_ctx.env_capacity = new_cap;
    return 0;
}

// -----------------------------
// Получение значения переменной окружения по ключу
// -----------------------------
const char *env_get(const char *key)
{
    if (!key) return NULL;

    for (int i = 0; i < g_ctx.env_count; i++)
    {
        char *p = strchr(g_ctx.env[i], '='); // ищем '=' в строке
        if (!p) continue; // некорректная запись пропускается
        size_t klen = p - g_ctx.env[i];      // длина ключа
        // сравниваем ключ с искомым
        if (strlen(key) == klen && strncmp(g_ctx.env[i], key, klen) == 0)
            return p + 1; // возвращаем значение после '='
    }
    return NULL; // переменная не найдена
}

// -----------------------------
// Установка или изменение переменной окружения
// -----------------------------
int env_set(const char *key, const char *value)
{
    if (!key || !*key || !value)
        return -1; // некорректные аргументы

    size_t key_len = strlen(key);

    // Сначала ищем, есть ли уже такая переменная
    for (int i = 0; i < g_ctx.env_count; i++)
    {
        char *eq = strchr(g_ctx.env[i], '=');
        if (!eq)
            continue;

        if ((size_t)(eq - g_ctx.env[i]) == key_len &&
            strncmp(g_ctx.env[i], key, key_len) == 0)
        {
            // Если переменная найдена, создаем новую строку key=value
            char *new_entry = malloc(key_len + strlen(value) + 2);
            if (!new_entry)
                return -1;

            sprintf(new_entry, "%s=%s", key, value);
            free(g_ctx.env[i]);
            g_ctx.env[i] = new_entry;
            return 0;
        }
    }

    // Если переменной нет — добавляем новую
    if (ensure_env_capacity() < 0)
        return -1;

    char *entry = malloc(key_len + strlen(value) + 2);
    if (!entry)
        return -1;

    sprintf(entry, "%s=%s", key, value);
    g_ctx.env[g_ctx.env_count++] = entry;

    return 0;
}

// -----------------------------
// Удаление переменной окружения
// -----------------------------
int env_unset(const char *key)
{
    if (!key) return -1;

    for (int i = 0; i < g_ctx.env_count; i++)
    {
        char *p = strchr(g_ctx.env[i], '=');
        if (!p) continue;

        size_t klen = p - g_ctx.env[i];
        if (strlen(key) == klen && strncmp(g_ctx.env[i], key, klen) == 0)
        {
            free(g_ctx.env[i]); // освобождаем память под удаляемую переменную

            // Сдвигаем оставшиеся элементы массива влево
            for (int j = i; j < g_ctx.env_count - 1; j++)
                g_ctx.env[j] = g_ctx.env[j+1];
            g_ctx.env_count--;
            return 0;
        }
    }
    return -1; // переменная не найдена
}

// -----------------------------
// Создание массива char* для execve и других функций
// -----------------------------
char **build_envp(void)
{
    char **envp = malloc((g_ctx.env_count + 1) * sizeof(char*));
    if (!envp) return NULL;

    for (int i = 0; i < g_ctx.env_count; i++)
        envp[i] = g_ctx.env[i]; // копируем указатели на строки
    envp[g_ctx.env_count] = NULL; // массив завершается NULL
    return envp;
}
