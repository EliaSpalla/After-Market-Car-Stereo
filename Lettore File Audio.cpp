#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <windows.h>  
#include <mmeapi.h>   

#pragma comment(lib, "winmm.lib")

using namespace std;

// Struttura per i primi byte essenziali del file
struct WAVHeader {
    char riff[4];           // "RIFF"
    int fileSize;
    char wave[4];           // "WAVE"
};

// Struttura per i parametri del formato
struct FormatChunk {
    short audioFormat;
    short numChannels;
    int sampleRate;
    int byteRate;
    short blockAlign;
    short bitsPerSample;
};

int main() {
    ifstream file("musica.wav", ios::binary);

    if (!file) {
        cerr << "Impossibile aprire il file 'musica.wav'!" << endl;
        return 1;
    }

    // 1. Leggiamo l'intestazione principale
    WAVHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(WAVHeader));

    if (string(header.riff, 4) != "RIFF" || string(header.wave, 4) != "WAVE") {
        cerr << "Non e' un file .wav valido!" << endl;
        file.close();
        return 1;
    }

    FormatChunk fmt = { 0 };
    int dataSize = 0;

    // 2. SCANSIONE UNIVERSALE DEI CHUNK
    // Questo ciclo legge il file a blocchi finché non trova "fmt " e "data", 
    // saltando qualsiasi metadato extra presente nel file.
    char chunkID[4];
    int chunkSize;

    while (file.read(chunkID, 4) && file.read(reinterpret_cast<char*>(&chunkSize), 4)) {
        string id(chunkID, 4);

        if (id == "fmt ") {
            // Abbiamo trovato i dati di formato!
            file.read(reinterpret_cast<char*>(&fmt), sizeof(FormatChunk));
            // Se il chunk 'fmt ' è più grande di 16 byte (rari casi), saltiamo il resto
            if (chunkSize > sizeof(FormatChunk)) {
                file.seekg(chunkSize - sizeof(FormatChunk), ios::cur);
            }
        }
        else if (id == "data") {
            // Abbiamo trovato l'inizio dell'audio vero e proprio!
            dataSize = chunkSize;
            break; // Usciamo dal ciclo, siamo pronti a leggere l'audio
        }
        else {
            // È un chunk extra (es. metadati). Lo saltiamo per andare al prossimo.
            file.seekg(chunkSize, ios::cur);
        }
    }

    if (dataSize == 0 || fmt.sampleRate == 0) {
        cerr << "Errore: Impossibile trovare i dati audio nel file!" << endl;
        file.close();
        return 1;
    }

    // Stampa delle informazioni reali
    cout << "=== LETTURA FILE WAV COMPLETATA ===" << endl;
    cout << "Canali               : " << (fmt.numChannels == 1 ? "Mono" : "Stereo") << endl;
    cout << "Frequenza            : " << fmt.sampleRate << " Hz" << endl;
    cout << "Risoluzione          : " << fmt.bitsPerSample << " bit" << endl;
    cout << "Dimensione audio     : " << dataSize << " byte" << endl;
    cout << "-----------------------------------" << endl;

    // 3. Lettura dei dati audio
    vector<char> audioBuffer(dataSize);
    file.read(audioBuffer.data(), dataSize);
    file.close();

    // 4. CONFIGURAZIONE SCHEDA AUDIO
    WAVEFORMATEX wfx;
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = fmt.numChannels;
    wfx.nSamplesPerSec = fmt.sampleRate;
    wfx.nAvgBytesPerSec = fmt.byteRate;
    wfx.nBlockAlign = fmt.blockAlign;
    wfx.wBitsPerSample = fmt.bitsPerSample;
    wfx.cbSize = 0;

    HWAVEOUT hWaveOut;
    MMRESULT result = waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL);

    if (result != MMSYSERR_NOERROR) {
        cerr << "Errore nell'apertura della scheda audio! Codice: " << result << endl;
        return 1;
    }

    // 5. PREPARAZIONE BUFFER
    WAVEHDR waveHeader;
    waveHeader.lpData = audioBuffer.data();
    waveHeader.dwBufferLength = dataSize;
    waveHeader.dwBytesRecorded = 0;
    waveHeader.dwUser = 0;
    waveHeader.dwFlags = 0;
    waveHeader.dwLoops = 0;

    waveOutPrepareHeader(hWaveOut, &waveHeader, sizeof(WAVEHDR));

    // 6. RIPRODUZIONE E CONTROLLO DELLA PAUSA
    cout << "In riproduzione..." << endl;
    waveOutWrite(hWaveOut, &waveHeader, sizeof(WAVEHDR));

    // SISTEMAZIONE DEL BUFFER DI INPUT:
    // Puliamo i vecchi caratteri residui per evitare che il programma si chiuda da solo
    cin.clear();
    fflush(stdin);

    cout << "Premi un tasto qualsiasi e poi INVIO per interrompere il programma." << endl;
    char pausa;
    cin >> pausa; // Questo costringe il terminale ad aspettare un vero input dall'utente

    // 7. PULIZIA
    waveOutReset(hWaveOut);
    waveOutUnprepareHeader(hWaveOut, &waveHeader, sizeof(WAVEHDR));
    waveOutClose(hWaveOut);

    cout << "Riproduzione terminata." << endl;
    return 0;
}