idf_component_register(SRCS "game.c" "wss_server_example.c" "keep_alive.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_https_server nvs_flash esp_timer esp_netif esp_eth esp_wifi esp_partition spiffs cjson
                    EMBED_TXTFILES "certs/servercert.pem"
                                   "certs/prvtkey.pem"
                                   "../front/index.html"
                                   "../front/admin.html"
                                   "../front/style.css"
                                   "../front/app.js")
