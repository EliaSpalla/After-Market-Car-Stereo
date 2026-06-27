#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <windows.h>  
#include <mmeapi.h>   

// Integrazione della libreria dr_mp3 per la decodifica
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"

// Collegamento automatico alla libreria multimediale di Windows
#pragma comment(lib, "winmm.lib")

using namespace std;

struct WAVHeader {
    char riff[4];      // Deve contenere "RIFF"
    int fileSize;      // Dimensione totale del file meno 8 byte
    char wave[4];      // Deve contenere "WAVE"
};

struct FormatChunk {
    short audioFormat;    // Tipo di compressione (1 = PCM Lineare)
    short numChannels;    // Numero di canali (1 = Mono, 2 = Stereo)
    int sampleRate;       // Frequenza di campionamento (es. 44100 Hz)
    int byteRate;         // Byte al secondo (Frequenza * BlockAlign)
    short blockAlign;     // Byte per singolo campione totale (Canali * BitPerSample / 8)
    short bitsPerSample;  // Risoluzione audio (es. 16 bit)
};

bool isCanzoneInRiproduzione = false;

string ottieniFormato(const string& percorsoFile);
bool controllaEstensioneMp3(ifstream& file);
bool controllaEstensioneWav(ifstream& file);
int riproduciWav(const string& percorsoFile);
int riproduciMp3(const string& percorsoFile);


bool avvioCanzone(const string& percorsoFile) {
    string formato = ottieniFormato(percorsoFile);

    if (formato == "null") {
        cerr << "Errore: Formato file non supportato o file non trovato." << endl;
        return false;
    }

    isCanzoneInRiproduzione = true;

    if (formato == "wav") {
        return (riproduciWav(percorsoFile) == 0);
    }
    else if (formato == "mp3") {
        return (riproduciMp3(percorsoFile) == 0);
    }

    return false;
}

// Analizza i primi byte del file per riconoscerne il tipo reale (Magic Numbers)
string ottieniFormato(const string& percorsoFile) {
    ifstream file(percorsoFile, ios::binary);
    if (!file) return "null";

    if (controllaEstensioneMp3(file)) return "mp3";
    if (controllaEstensioneWav(file)) return "wav";

    return "null";
}

bool controllaEstensioneWav(ifstream& file) {
    file.clear();
    file.seekg(0, ios::beg);

    WAVHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(WAVHeader));

    return (string(header.riff, 4) == "RIFF" && string(header.wave, 4) == "WAVE");
}

bool controllaEstensioneMp3(ifstream& file) {
    file.clear();
    file.seekg(0, ios::beg);

    unsigned char header[3];
    file.read(reinterpret_cast<char*>(header), 3);

    // Verifica tag ID3 o frame audio MP3 standard (0xFFE0)
    if (header[0] == 0x49 && header[1] == 0x44 && header[2] == 0x33) return true;
    if (header[0] == 0xFF && (header[1] & 0xE0) == 0xE0) return true;

    return false;
}


int riproduciMp3(const string& percorsoFile) {
    drmp3 mp3;

    if (!drmp3_init_file(&mp3, percorsoFile.c_str(), NULL)) {
        cerr << "Errore MP3: Impossibile decodificare il file." << endl;
        isCanzoneInRiproduzione = false;
        return 1;
    }

    // Configurazione del formato di output per la scheda audio Windows
    WAVEFORMATEX wfx = { 0 };
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = mp3.channels;
    wfx.nSamplesPerSec = mp3.sampleRate;
    wfx.wBitsPerSample = 16; // Output forzato a 16-bit per massima compatibilità
    wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    // Gestione sincrona tramite eventi hardware Windows
    HANDLE hEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    HWAVEOUT hWaveOut;

    if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, (DWORD_PTR)hEvent, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(hEvent);
        drmp3_uninit(&mp3);
        isCanzoneInRiproduzione = false;
        return 1;
    }

    const int BUFFER_SIZE = 4096;
    float floatBuffer[BUFFER_SIZE];
    vector<short> buffer16Bit(BUFFER_SIZE); // Memorizzazione persistente fuori dal ciclo

    cout << "In riproduzione MP3: " << percorsoFile << endl;

    while (isCanzoneInRiproduzione) {
        drmp3_uint64 framesRead = drmp3_read_pcm_frames_f32(&mp3, BUFFER_SIZE / mp3.channels, floatBuffer);
        if (framesRead == 0) break; // Fine del file o errore

        int totalSamples = framesRead * mp3.channels;

        // Conversione dei campioni: Float (-1.0 a 1.0) -> Short (-32768 a 32767)
        for (int i = 0; i < totalSamples; ++i) {
            float sample = floatBuffer[i];
            if (sample > 1.0f)  sample = 1.0f;
            if (sample < -1.0f) sample = -1.0f;
            buffer16Bit[i] = static_cast<short>(sample * 32767.0f);
        }

        WAVEHDR waveHeader = { 0 };
        waveHeader.lpData = reinterpret_cast<LPSTR>(buffer16Bit.data());
        waveHeader.dwBufferLength = totalSamples * sizeof(short);

        waveOutPrepareHeader(hWaveOut, &waveHeader, sizeof(WAVEHDR));
        waveOutWrite(hWaveOut, &waveHeader, sizeof(WAVEHDR));

        // Mette in pausa il thread corrente finché la scheda audio non richiede altri dati
        WaitForSingleObject(hEvent, INFINITE);
        waveOutUnprepareHeader(hWaveOut, &waveHeader, sizeof(WAVEHDR));
    }

    waveOutClose(hWaveOut);
    CloseHandle(hEvent);
    drmp3_uninit(&mp3);
    isCanzoneInRiproduzione = false;
    return 0;
}


int riproduciWav(const string& percorsoFile) {
    ifstream file(percorsoFile, ios::binary);
    if (!file) {
        isCanzoneInRiproduzione = false;
        return 1;
    }

    FormatChunk fmt = { 0 };
    int dataSize = 0;
    char chunkID[4];
    int chunkSize;

    // Scansione della struttura interna del file WAV (Subchunks)
    while (file.read(chunkID, 4) && file.read(reinterpret_cast<char*>(&chunkSize), 4)) {
        string id(chunkID, 4);
        if (id == "fmt ") {
            file.read(reinterpret_cast<char*>(&fmt), sizeof(FormatChunk));
            if (chunkSize > sizeof(FormatChunk)) {
                file.seekg(chunkSize - sizeof(FormatChunk), ios::cur);
            }
        }
        else if (id == "data") {
            dataSize = chunkSize;
            break;
        }
        else {
            file.seekg(chunkSize, ios::cur);
        }
    }

    if (dataSize == 0 || fmt.sampleRate == 0) {
        file.close();
        isCanzoneInRiproduzione = false;
        return 1;
    }

    vector<char> audioBuffer(dataSize);
    file.read(audioBuffer.data(), dataSize);
    file.close();

    WAVEFORMATEX wfx = { 0 };
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = fmt.numChannels;
    wfx.nSamplesPerSec = fmt.sampleRate;
    wfx.nAvgBytesPerSec = fmt.byteRate;
    wfx.nBlockAlign = fmt.blockAlign;
    wfx.wBitsPerSample = fmt.bitsPerSample;

    HANDLE hEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    HWAVEOUT hWaveOut;
    waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, (DWORD_PTR)hEvent, 0, CALLBACK_EVENT);

    WAVEHDR waveHeader = { 0 };
    waveHeader.lpData = audioBuffer.data();
    waveHeader.dwBufferLength = dataSize;

    cout << "In riproduzione WAV: " << percorsoFile << endl;
    waveOutPrepareHeader(hWaveOut, &waveHeader, sizeof(WAVEHDR));
    waveOutWrite(hWaveOut, &waveHeader, sizeof(WAVEHDR));

    // Monitoraggio a blocchi temporizzati per permettere l'interruzione anticipata
    while (isCanzoneInRiproduzione && !(waveHeader.dwFlags & WHDR_DONE)) {
        WaitForSingleObject(hEvent, 100);
    }

    waveOutReset(hWaveOut);
    waveOutUnprepareHeader(hWaveOut, &waveHeader, sizeof(WAVEHDR));
    waveOutClose(hWaveOut);
    CloseHandle(hEvent);

    isCanzoneInRiproduzione = false;
    return 0;
}

// Funzione esterna richiamabile dal ponte d'interfaccia
void fermaCanzone() {
    isCanzoneInRiproduzione = false;
}


int main() {
    string percorsoCompleto;
    cout << "Inserisci il percorso assoluto del file: ";

    getline(cin, percorsoCompleto);

    avvioCanzone(percorsoCompleto);
    return 0;
}