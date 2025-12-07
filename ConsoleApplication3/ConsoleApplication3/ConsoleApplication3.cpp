// ConsoleApplication3.cpp : Ce fichier contient la fonction 'main'. L'exécution du programme commence et se termine à cet endroit.
//

#include "Global.h"
#include <iostream>


std::mutex countMutex;

void filereader(const  std::string& filename)
{

    std::ifstream if_(filename);

    if (!if_) {
        MessageBox(NULL, L"[FileReader] Could not open file:" ,  L"Message file " , MB_OK | MB_ICONEXCLAMATION);
        std::lock_guard<std::mutex> lock(countMutex);
        std::cout << "[FileReader] Could not open file: " << filename << std::endl;
        
        return;

    }

  
        while (running.load()) {
            while (std::getline(if_, file_content)) {
                {
                    std::lock_guard <std::mutex> lk(countMutex);
                    std::cout << file_content << std::endl; 

                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));

        }
    


}

void loggerv1() {
    int tick = 0;
    time_t starttime = time(nullptr);
    time_t endtime;

    std::cout << "running = " << running.load() << std::endl;

    while (running.load()) {
        {
            std::lock_guard<std::mutex> lk(countMutex);
            std::cout << "logger " << ++tick << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    endtime = time(nullptr);
    double duration = difftime(endtime, starttime);

    std::wstringstream ws;
    ws << L"duration " << duration;

    MessageBoxW(NULL, ws.str().c_str(), L"Duration", MB_OK | MB_ICONASTERISK);
}

void logger() {

    int tick = 0;
    time_t  starttime = time(nullptr);
    time_t endtilme;
    std::cout << running.load()  << std::endl;
    while (running.load()) {

        {

            std::lock_guard<std::mutex> lk(countMutex);
            std::cout << "loggger" << ++tick << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));

    }
    endtilme = time(nullptr);

    double  duration = difftime(endtilme, starttime);
    std::stringstream ss; 
    ss << duration; 
    std::string mes  = "duration " +  ss.str();
    std::cout << mes << std::endl;
    MessageBox(NULL, (LPCWSTR)mes.c_str(), L"Duration",MB_OK|   MB_ICONASTERISK);
    std::wstringstream ws;
    ws << L"duration " << duration;

    MessageBoxW(NULL, ws.str().c_str(), L"Duration", MB_OK | MB_ICONASTERISK);
}


int main()
{
    running.store(true);
    std::thread t(logger);
    std::this_thread::sleep_for(std::chrono::seconds(3));
    running.store(false);
    t.join();

    std::cout << "Hello World!\n";
}

// Exécuter le programme : Ctrl+F5 ou menu Déboguer > Exécuter sans débogage
// Déboguer le programme : F5 ou menu Déboguer > Démarrer le débogage

// Astuces pour bien démarrer : 
//   1. Utilisez la fenêtre Explorateur de solutions pour ajouter des fichiers et les gérer.
//   2. Utilisez la fenêtre Team Explorer pour vous connecter au contrôle de code source.
//   3. Utilisez la fenêtre Sortie pour voir la sortie de la génération et d'autres messages.
//   4. Utilisez la fenêtre Liste d'erreurs pour voir les erreurs.
//   5. Accédez à Projet > Ajouter un nouvel élément pour créer des fichiers de code, ou à Projet > Ajouter un élément existant pour ajouter des fichiers de code existants au projet.
//   6. Pour rouvrir ce projet plus tard, accédez à Fichier > Ouvrir > Projet et sélectionnez le fichier .sln.
