// AppSenderQueue.cpp : Ce fichier contient la fonction 'main'. L'exécution du programme commence et se termine à cet endroit.
//

#include <iostream>
#include <nlohmann/json.hpp>
#include <map>
#include <thread>
#include <string> 
#include <fstream>
#include <sstream>
#include <boost/beast/core.hpp>
#include  <boost/beast.hpp>
#include  <boost/beast/http.hpp>
#include  <boost/asio/ip/tcp.hpp>

namespace beast = boost::beast;
namespace  http = beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;
// This function produces an HTTP response for the given request.
void handle_request(http::request<http::string_body>&& req, http::response<http::string_body>& res)
{

}







using json = nlohmann::json;


void runn_json() {


    json _object_json = {
        {"name" , "ayoub smayen"} ,
        {"job" , "software "} ,
        {  "is_student" , false } ,
        {  "skills" , {"c++" , "c" , "java" , "go" , "c#" , "php " , "python"}}

    };


    std::cout << _object_json.dump() << std::endl;
    _object_json["job"] = "java developers";
    std::cout << _object_json.dump(2) << std::endl;


}

int main()
{

    std::thread t([] {
        runn_json();
        });

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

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
