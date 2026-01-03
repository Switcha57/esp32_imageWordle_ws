#include "game.h"
#include <esp_log.h>
#include <esp_spiffs.h>
#include <nvs_flash.h>
#include <nvs.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include <cJSON.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/param.h>

static const char *TAG = "GAME";
#define STORAGE_BASE_PATH "/spiffs"
#define IMAGE_PATH "/spiffs/target.bmp"
#define NVS_NAMESPACE "game"
#define KEY_WORD "word"
#define MAX_IMAGE_SIZE (250 * 1024) 

#define MAX_SESSIONS 10
#define SESSION_ID_LEN 16

typedef struct {
    char id[SESSION_ID_LEN + 1];
    int last_distance;
    time_t last_activity;
    bool active;
} game_session_t;

static game_session_t sessions[MAX_SESSIONS];
static char target_word[MAX_WORD_LEN] = "WORDLE";

// Helper: Min function
static int min3(int a, int b, int c) {
    if (a < b && a < c) return a;
    if (b < c) return b;
    return c;
}

// Levenshtein Distance
static int levenshtein(const char *s1, const char *s2) {
    unsigned int x, y, s1len, s2len;
    s1len = strlen(s1);
    s2len = strlen(s2);
    unsigned int matrix[s2len+1][s1len+1];
    matrix[0][0] = 0;
    for (x = 1; x <= s2len; x++) matrix[x][0] = matrix[x-1][0] + 1;
    for (y = 1; y <= s1len; y++) matrix[0][y] = matrix[0][y-1] + 1;
    for (x = 1; x <= s2len; x++) {
        for (y = 1; y <= s1len; y++) {
            matrix[x][y] = min3(matrix[x-1][y] + 1, matrix[x][y-1] + 1, matrix[x-1][y-1] + (s1[y-1] == s2[x-1] ? 0 : 1));
        }
    }
    return matrix[s2len][s1len];
}

static void load_state() {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &my_handle);
    if (err == ESP_OK) {
        size_t len = MAX_WORD_LEN;
        nvs_get_str(my_handle, KEY_WORD, target_word, &len);
        nvs_close(my_handle);
        ESP_LOGI(TAG, "Loaded target word: %s", target_word);
    }
}

static void save_word(const char *word) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &my_handle);
    if (err == ESP_OK) {
        nvs_set_str(my_handle, KEY_WORD, word);
        nvs_commit(my_handle);
        nvs_close(my_handle);
        strncpy(target_word, word, MAX_WORD_LEN - 1);
        ESP_LOGI(TAG, "Saved target word: %s", target_word);
    }
}

static game_session_t* get_session(const char *id) {
    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (sessions[i].active && strcmp(sessions[i].id, id) == 0) {
            sessions[i].last_activity = time(NULL);
            return &sessions[i];
        }
    }
    return NULL;
}

static game_session_t* create_session() {
    // Find empty or oldest
    int idx = -1;
    time_t oldest = 0xFFFFFFFF;
    
    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (!sessions[i].active) {
            idx = i;
            break;
        }
        if (sessions[i].last_activity < oldest) {
            oldest = sessions[i].last_activity;
            idx = i;
        }
    }
    
    if (idx != -1) {
        snprintf(sessions[idx].id, SESSION_ID_LEN + 1, "%08x%08x", (unsigned int)rand(), (unsigned int)time(NULL));
        sessions[idx].active = true;
        sessions[idx].last_activity = time(NULL);
        sessions[idx].last_distance = strlen(target_word); // Start with max perturbation
        ESP_LOGI(TAG, "Created session %s at index %d", sessions[idx].id, idx);
        return &sessions[idx];
    }
    return NULL;
}

esp_err_t game_init(void) {
    esp_vfs_spiffs_conf_t conf = {
      .base_path = STORAGE_BASE_PATH,
      .partition_label = NULL,
      .max_files = 5,
      .format_if_mount_failed = true
    };
    
    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK) {
        if (ret == ESP_FAIL) ESP_LOGE(TAG, "Failed to mount or format filesystem");
        else if (ret == ESP_ERR_NOT_FOUND) ESP_LOGE(TAG, "Failed to find SPIFFS partition");
        else ESP_LOGE(TAG, "Failed to initialize SPIFFS (%s)", esp_err_to_name(ret));
        return ret;
    }
    
    load_state();
    srand(time(NULL));
    return ESP_OK;
}

// Handlers

esp_err_t game_session_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "Session handler called");
    game_session_t *s = create_session();
    if (!s) return httpd_resp_send_500(req);
    
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "session_id", s->id);
    const char *json = cJSON_PrintUnformatted(root);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, strlen(json));
    cJSON_Delete(root);
    free((void*)json);
    return ESP_OK;
}

esp_err_t game_upload_word_handler(httpd_req_t *req) {
    char content[MAX_WORD_LEN];
    int len = MIN(req->content_len, MAX_WORD_LEN - 1);
    if (len <= 0) return httpd_resp_send_500(req);
    
    int ret = httpd_req_recv(req, content, len);
    if (ret <= 0) return ESP_FAIL;
    content[len] = 0;
    
    // Trim
    while(len > 0 && (content[len-1] == '\r' || content[len-1] == '\n')) content[--len] = 0;
    
    save_word(content);
    httpd_resp_send(req, "Word updated", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

esp_err_t game_upload_image_handler(httpd_req_t *req) {
    if (req->content_len > MAX_IMAGE_SIZE) {
        ESP_LOGE(TAG, "Image too large: %d", req->content_len);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Image too large (max 250KB)");
        return ESP_FAIL;
    }

    FILE *f = fopen(IMAGE_PATH, "wb");
    if (!f) {
        ESP_LOGE(TAG, "Failed to open image file for writing");
        return httpd_resp_send_500(req);
    }

    char *buf = malloc(1024);
    int remaining = req->content_len;
    while (remaining > 0) {
        int to_read = MIN(remaining, 1024);
        int ret = httpd_req_recv(req, buf, to_read);
        if (ret <= 0) {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT) continue;
            free(buf);
            fclose(f);
            return ESP_FAIL;
        }
        fwrite(buf, 1, ret, f);
        remaining -= ret;
    }
    free(buf);
    fclose(f);
    ESP_LOGI(TAG, "Image uploaded successfully");
    httpd_resp_send(req, "Image uploaded", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

esp_err_t game_guess_handler(httpd_req_t *req) {
    char buf[128];
    int ret = httpd_req_recv(req, buf, MIN(req->content_len, sizeof(buf)-1));
    if (ret <= 0) return ESP_FAIL;
    buf[ret] = 0;
    
    cJSON *root = cJSON_Parse(buf);
    if (!root) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
    
    cJSON *sid = cJSON_GetObjectItem(root, "session_id");
    cJSON *word = cJSON_GetObjectItem(root, "word");
    
    if (!sid || !word || !cJSON_IsString(sid) || !cJSON_IsString(word)) {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing session_id or word");
    }
    
    game_session_t *s = get_session(sid->valuestring);
    if (!s) {
        cJSON_Delete(root);
        return httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "Invalid session");
    }
    
    int dist = levenshtein(word->valuestring, target_word);
    s->last_distance = dist;
    
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddNumberToObject(resp, "distance", dist);
    const char *resp_str = cJSON_PrintUnformatted(resp);
    
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    
    cJSON_Delete(root);
    cJSON_Delete(resp);
    free((void*)resp_str);
    return ESP_OK;
}

esp_err_t game_image_handler(httpd_req_t *req) {
    char session_id[32] = {0};
    
    // Try to get session_id from query
    char *buf;
    size_t buf_len;
    buf_len = httpd_req_get_url_query_len(req) + 1;
    if (buf_len > 1) {
        buf = malloc(buf_len);
        if (httpd_req_get_url_query_str(req, buf, buf_len) == ESP_OK) {
            httpd_query_key_value(buf, "session_id", session_id, sizeof(session_id));
        }
        free(buf);
    }

    int distance = strlen(target_word); // Default max
    if (strlen(session_id) > 0) {
        game_session_t *s = get_session(session_id);
        if (s) distance = s->last_distance;
    }

    FILE *f = fopen(IMAGE_PATH, "rb");
    if (!f) return httpd_resp_send_404(req);
    
    // Check file size
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);

    char header[54];
    if (fread(header, 1, 54, f) != 54) {
        fclose(f);
        return httpd_resp_send_500(req);
    }
    
    httpd_resp_set_type(req, "image/bmp");
    httpd_resp_send_chunk(req, header, 54);
    
    long data_size = fsize - 54;
    // Calculate chunks
    // If distance is 0, 1 chunk (no shuffle)
    // If distance is high, many chunks
    int n_chunks = 1;
    if (distance > 0) {
        n_chunks = 10 + (distance * 10);
    }
    if (n_chunks > 200) n_chunks = 200; // Cap
    
    int chunk_size = data_size / n_chunks;
    // Align to 3 bytes
    chunk_size = (chunk_size / 3) * 3;
    if (chunk_size == 0) chunk_size = 3;
    
    // Recalculate n_chunks
    n_chunks = data_size / chunk_size;
    
    // Create permutation
    int *perm = malloc(n_chunks * sizeof(int));
    for(int i=0; i<n_chunks; i++) perm[i] = i;
    
    // Shuffle
    if (distance > 0) {
        for(int i=n_chunks-1; i>0; i--) {
            int j = rand() % (i+1);
            int tmp = perm[i];
            perm[i] = perm[j];
            perm[j] = tmp;
        }
    }
    
    char *img_buf = malloc(chunk_size);
    for (int i=0; i<n_chunks; i++) {
        int target_idx = perm[i];
        fseek(f, 54 + (target_idx * chunk_size), SEEK_SET);
        size_t r = fread(img_buf, 1, chunk_size, f);
        httpd_resp_send_chunk(req, img_buf, r);
    }
    
    // Send remainder if any (unshuffled, end of file)
    long remaining = data_size - (n_chunks * chunk_size);
    if (remaining > 0) {
        fseek(f, 54 + (n_chunks * chunk_size), SEEK_SET);
        if (remaining > chunk_size) free(img_buf), img_buf = malloc(remaining);
        fread(img_buf, 1, remaining, f);
        httpd_resp_send_chunk(req, img_buf, remaining);
    }

    httpd_resp_send_chunk(req, NULL, 0); // Finish
    
    free(perm);
    free(img_buf);
    fclose(f);
    return ESP_OK;
}
