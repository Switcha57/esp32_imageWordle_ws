const API_BASE = "";
let sessionId = localStorage.getItem('wordle_session_id');

// Game Elements
const imgEl = document.getElementById('game-image');
const guessInput = document.getElementById('guess-input');
const submitBtn = document.getElementById('submit-btn');
const statusEl = document.getElementById('status');
const distEl = document.getElementById('distance-display');

// Admin Elements
const setWordBtn = document.getElementById('set-word-btn');
const uploadImgBtn = document.getElementById('upload-image-btn');

async function init() {
    if (!sessionId) {
        await startSession();
    }
    refreshImage();
}

async function startSession() {
    try {
        const res = await fetch(`${API_BASE}/session`);
        if (!res.ok) throw new Error('Failed to create session');
        const data = await res.json();
        sessionId = data.session_id;
        localStorage.setItem('wordle_session_id', sessionId);
        showStatus('New session started', 'info');
    } catch (e) {
        showStatus(e.message, 'error');
    }
}

function refreshImage() {
    if (!sessionId || !imgEl) return;
    // Add timestamp to bypass browser cache
    imgEl.src = `${API_BASE}/image?session_id=${sessionId}&t=${Date.now()}`;
}

async function submitGuess() {
    const word = guessInput.value.trim().toUpperCase();
    if (!word) return;
    
    if(submitBtn) submitBtn.disabled = true;
    showStatus('Checking...', 'info');
    
    try {
        const res = await fetch(`${API_BASE}/guess`, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ session_id: sessionId, word: word })
        });
        
        if (res.status === 401) {
            // Session expired
            await startSession();
            if(submitBtn) submitBtn.disabled = false;
            return submitGuess();
        }
        
        if (!res.ok) throw new Error('Guess failed');
        
        const data = await res.json();
        
        if (data.distance === 0) {
            showStatus(`CORRECT! The word was ${word}`, 'success');
            if(distEl) distEl.innerText = "0 (Solved!)";
        } else {
            showStatus(`Incorrect. Distance: ${data.distance}`, 'info');
            if(distEl) distEl.innerText = data.distance;
        }
        
        refreshImage();
        if(guessInput) guessInput.value = '';
        
    } catch (e) {
        showStatus(e.message, 'error');
    } finally {
        if(submitBtn) submitBtn.disabled = false;
    }
}

function showStatus(msg, type) {
    if (!statusEl) return;
    statusEl.innerText = msg;
    statusEl.className = `status ${type}`;
    // Clear after 3s if info
    if (type === 'info') setTimeout(() => statusEl.className = 'status', 3000);
}

// Game Page Listeners
if (submitBtn) {
    submitBtn.addEventListener('click', submitGuess);
}

if (guessInput) {
    guessInput.addEventListener('keypress', (e) => {
        if (e.key === 'Enter') submitGuess();
    });
}

// Admin Page Functions
async function uploadWord() {
    const wordInput = document.getElementById('admin-word');
    if(!wordInput) return;
    const word = wordInput.value;
    if(!word) return;
    
    try {
        await fetch(`${API_BASE}/setup/word`, { method: 'POST', body: word });
        alert('Word set!');
        wordInput.value = '';
    } catch(e) {
        alert('Error setting word: ' + e.message);
    }
}

async function uploadImage() {
    const fileInput = document.getElementById('admin-file');
    if(!fileInput || fileInput.files.length === 0) return;
    const file = fileInput.files[0];
    
    try {
        await fetch(`${API_BASE}/setup/image`, { method: 'POST', body: file });
        alert('Image uploaded!');
        fileInput.value = '';
    } catch(e) {
        alert('Error uploading image: ' + e.message);
    }
}

// Admin Page Listeners
if (setWordBtn) {
    setWordBtn.addEventListener('click', uploadWord);
}

if (uploadImgBtn) {
    uploadImgBtn.addEventListener('click', uploadImage);
}

// Initialize Game if on game page
if (imgEl) {
    init();
}