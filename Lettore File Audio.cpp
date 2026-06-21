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

ifstream canzone;

string checkFormato(ifstream &canzone);
int letturaAudioWav(ifstream &canzone);
int letturaAudioMp3(ifstream &canzone);

bool avvioCanzone(string nomeFile) {
    canzone.open(nomeFile, ios::binary);

    if (!canzone) {
        cerr << "Impossibile aprire il file" << endl;
        return false;
    }
    
    string formato = checkFormato(canzone);
    
    if (formato == "wav") {
        letturaAudioWav(canzone);
        return true;
    }
    else if (formato == "mp3") {
        letturaAudioMp3(canzone);
        return true;
    }else{
        cerr << "formato non riconosciuto tra wav o mp3";
        canzone.close();
        return false;
    }

}

/*
    IMPORTANTISSIMO da aggiungere il controllo dei file mp3
*/
string checkFormato(ifstream &canzone) {
    WAVHeader header;
    canzone.read(reinterpret_cast<char*>(&header), sizeof(WAVHeader));

    if (string(header.riff, 4) == "RIFF" || string(header.wave, 4) == "WAVE") {
        return "wav";
    //controllo mp3
    }else if(false){
        return "mp3";
    }

    return 0;
}

int letturaAudioMp3(ifstream &canzone) {

    return 0;
}

int letturaAudioWav(ifstream &canzone) {
    


    FormatChunk fmt = { 0 };
    int dataSize = 0;

    // 2. SCANSIONE UNIVERSALE DEI CHUNK
    // Questo ciclo legge il file a blocchi finché non trova "fmt " e "data", 
    // saltando qualsiasi metadato extra presente nel file.
    char chunkID[4];
    int chunkSize;

    while (canzone.read(chunkID, 4) && canzone.read(reinterpret_cast<char*>(&chunkSize), 4)) {
        string id(chunkID, 4);

        if (id == "fmt ") {
            // Abbiamo trovato i dati di formato!
            canzone.read(reinterpret_cast<char*>(&fmt), sizeof(FormatChunk));
            // Se il chunk 'fmt ' è più grande di 16 byte (rari casi), saltiamo il resto
            if (chunkSize > sizeof(FormatChunk)) {
                canzone.seekg(chunkSize - sizeof(FormatChunk), ios::cur);
            }
        }
        else if (id == "data") {
            // Abbiamo trovato l'inizio dell'audio vero e proprio!
            dataSize = chunkSize;
            break; // Usciamo dal ciclo, siamo pronti a leggere l'audio
        }
        else {
            // È un chunk extra (es. metadati). Lo saltiamo per andare al prossimo.
            canzone.seekg(chunkSize, ios::cur);
        }
    }

    if (dataSize == 0 || fmt.sampleRate == 0) {
        cerr << "Errore: Impossibile trovare i dati audio nel file!" << endl;
        canzone.close();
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
    canzone.read(audioBuffer.data(), dataSize);
    canzone.close();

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

int main() {
    string nomeFile;
    cout << "nome del file da aprire: ";
    cin >> nomeFile;
    avvioCanzone(nomeFile);

    return 0;
}

