#ifndef GAME_H
#define GAME_H

#include <esp_err.h>
#include <esp_http_server.h>
#include <stdint.h>

#define MAX_WORD_LEN 32

// Initialize game system
esp_err_t game_init(void);

// HTTP Handlers
esp_err_t game_upload_image_handler(httpd_req_t *req);
esp_err_t game_upload_word_handler(httpd_req_t *req);
esp_err_t game_guess_handler(httpd_req_t *req); // Expects JSON
esp_err_t game_image_handler(httpd_req_t *req); // Returns BMP
esp_err_t game_session_handler(httpd_req_t *req); // Creates/Resets session

#endif
