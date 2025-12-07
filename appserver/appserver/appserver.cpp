// appserver.cpp : Ce fichier contient la fonction 'main'. L'exécution du programme commence et se termine à cet endroit.
//
#include "Include.h"
#include "ThreadSafe.hpp"
#include "ConsumerProducer.hpp"
#include <iostream>
#include <vector>
#pragma once 

std::vector <std::thread> threads ;
int main()
{

    ThreadSafe <int> q;
    std::thread prod_thread( producer<int>, std::ref(q));
   // std::thread prod_thread2(producer <int>, std::ref(q));
    std::thread consumer_app(consumer<int>, std::ref(q));

    threads.push_back(std::move(prod_thread));
   // threads.emplace_back(std::move(prod_thread2));
    threads.push_back(std::move(consumer_app));
    for (auto& vect : threads) if (vect.joinable()) vect.join();
    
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
