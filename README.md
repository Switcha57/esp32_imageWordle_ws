# ESP32 Image Wordle Project

This project is an ESP32-based "Image Wordle" game server. It runs an HTTPS WebSocket server that allows clients to:
1.  **Setup Phase:** Upload an image and a target word.
2.  **Game Phase:** Users guess the word. The image is revealed or perturbed based on guesses (implementation details to be refined).

The project is built using the ESP-IDF framework and utilizes:
*   **HTTPS Server:** For serving the game web interface (`index.html`, `app.js`, etc.) securely.
*   **WebSockets:** For real-time communication between the game client and the ESP32.
*   **Keep-Alive:** Custom logic to manage client connections.

## Project Structure

*   `main/`: Core source code (`wss_server_example.c`, `game.c`, etc.).
*   `front/`: Frontend assets (HTML, JS, CSS). These are embedded into the firmware.
*   `managed_components/`: External dependencies managed by ESP-IDF.

## Setup & Build

1.  **Configure:**
    ```bash
    idf.py menuconfig
    ```
    Set up your Wi-Fi SSID and Password under "Example Connection Configuration".

2.  **Build:**
    ```bash
    idf.py build
    ```

3.  **Flash & Monitor:**
    ```bash
    idf.py -p PORT flash monitor
    ```

## Roadmap & Next Steps

We are currently iterating on the gameplay and performance. The immediate next steps for development are:

1.  **Improve Perturbation Function:** The current algorithm for obfuscating/revealing the image is too punitive. We need a more balanced approach that makes the game fun but challenging.
2.  **Optimize Image Handling:** Image upload and serving are currently bottlenecks. Large images cause slow serving times and occasional silent failures. This needs profiling and optimization (possibly using a more efficient storage format or chunked transfer).
3.  **Evaluate HTTPS Overhead:** The SSL/TLS encryption adds significant overhead to the ESP32. We need to evaluate if the security benefits outweigh the performance cost for this specific game application. Downgrading to HTTP (or allowing an option) might be necessary to improve responsiveness.