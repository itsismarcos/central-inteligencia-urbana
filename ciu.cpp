#define UNICODE
#define _UNICODE
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <random>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <fstream>
#include <algorithm>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")

// =========================================================================
// IDs DOS CONTROLES DA INTERFACE
// =========================================================================
#define ID_EDIT_CIDADE      101
#define ID_BTN_BUSCAR_CID   102
#define ID_BTN_EXPORTAR     103

#define ID_CHAT_LOG         201
#define ID_CHAT_INPUT       202
#define ID_BTN_SEND         203
#define ID_BTN_CMD_CLIMA    204
#define ID_BTN_CMD_INFO     205
#define ID_BTN_CMD_AERO     206
#define ID_BTN_CMD_GEO      207
#define ID_BTN_CMD_TUDO     208

#define ID_EDIT_ORIGEM      301
#define ID_EDIT_DESTINO     302
#define ID_BTN_ROTA_LIVRE   303
#define ID_BTN_ROTA_AERO    304
#define ID_BTN_ROTA_REPRESA 305
#define ID_BTN_ROTA_PARQUE  306
#define ID_BTN_ROTA_UFU     307

#define ID_BTN_GRAF_POP     401
#define ID_BTN_GRAF_DIST    402
#define ID_BTN_GRAF_DENS    403

#define ID_BTN_QUIZ_OPT1    501
#define ID_BTN_QUIZ_OPT2    502
#define ID_BTN_QUIZ_OPT3    503
#define ID_BTN_QUIZ_NEXT    504

// =========================================================================
// ESTRUTURAS E ESTADO GLOBAL
// =========================================================================
std::string cidadeAtual = "Uberlandia";
std::wstring cidadeExibicao = L"Uberlândia - MG";
std::map<std::string, std::string> dadosWolfram;
std::vector<std::string> famososLocal;

std::wstring statusSincronizacao = L"● Online | Dados Sincronizados (PT-BR)";
std::wstring resultadoRotaTexto = L"Informe a origem e o destino (ou use os atalhos) para calcular tempo e custos.";
std::string ultimaRotaRelatorio = "Nenhuma rota calculada nesta sessão.";

// Modo do gráfico regional: 0 = População, 1 = Distância de Uberlândia (km), 2 = Densidade (hab/km²)
int modoGrafico = 0;

// Estado do Quiz Interativo
struct PerguntaQuiz {
    std::wstring enunciado;
    std::wstring opcoes[3];
    int correta; // 0, 1 ou 2
};

PerguntaQuiz quizAtual;
int quizAcertos = 0;
int quizTotal = 0;
bool quizRespondido = false;
std::wstring feedbackQuiz = L"Escolha uma alternativa abaixo para testar seus conhecimentos!";

// Controles Globais
HWND hMainWnd, hEditCidade, hChatLog, hChatInput, hEditOrigem, hEditDestino;
HWND hBtnOpt1, hBtnOpt2, hBtnOpt3;
HFONT hFontTitle, hFontSub, hFontCardTitle, hFontBody, hFontBold, hFontSmall;
HBRUSH hBrushBg, hBrushCard, hBrushInput;

// =========================================================================
// UTILITÁRIOS DE STRING, ENCODING E TRADUÇÃO
// =========================================================================
std::wstring utf8ToWide(const std::string& str) {
    if (str.empty()) return L"";
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
    std::wstring wstrTo(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
    return wstrTo;
}

std::string wideToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
    std::string strTo(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
    return strTo;
}

std::string urlEncode(const std::string& value) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex;
    for (unsigned char c : value) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << c;
        } else if (c == ' ') {
            escaped << "%20";
        } else {
            escaped << '%' << std::setw(2) << int((unsigned char)c);
        }
    }
    return escaped.str();
}

void substituirTudo(std::string& str, const std::string& de, const std::string& para) {
    if (de.empty()) return;
    size_t pos = 0;
    while ((pos = str.find(de, pos)) != std::string::npos) {
        str.replace(pos, de.length(), para);
        pos += para.length();
    }
}

std::string limparJson(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            if (s[i + 1] == 'n') { out += '\n'; i++; }
            else if (s[i + 1] == '"') { out += '"'; i++; }
            else if (s[i + 1] == '\\') { out += '\\'; i++; }
            else out += s[i];
        } else {
            out += s[i];
        }
    }
    return out;
}

std::string traduzirTextoWolfram(std::string s) {
    substituirTudo(s, " | ", "\n• ");
    if (!s.empty() && s.substr(0, 3) != "• ") s = "• " + s;

    // Clima e Tempo
    substituirTudo(s, "heat index:", "Sensação térmica:");
    substituirTudo(s, "relative humidity:", "Umidade relativa:");
    substituirTudo(s, "wind:", "Vento:");
    substituirTudo(s, "mostly cloudy", "Parcialmente nublado");
    substituirTudo(s, "partly cloudy", "Parcialmente nublado");
    substituirTudo(s, "cloudy", "Nublado");
    substituirTudo(s, "clear", "Céu limpo");
    substituirTudo(s, "sunny", "Ensolarado");
    substituirTudo(s, "light rain", "Chuva leve");
    substituirTudo(s, "rain", "Chuva");

    // Demografia e Economia
    substituirTudo(s, "city population", "População Urbana");
    substituirTudo(s, "metro area population", "Região Metropolitana");
    substituirTudo(s, "people", "habitantes");
    substituirTudo(s, "country rank:", "Ranking no Brasil:");
    substituirTudo(s, "28th", "28º lugar");
    substituirTudo(s, "1st", "1º lugar");
    substituirTudo(s, "2nd", "2º lugar");
    substituirTudo(s, "3rd", "3º lugar");
    substituirTudo(s, "th)", "º lugar)");
    substituirTudo(s, "estimate", "estimativa");
    substituirTudo(s, "Uberlandia metro area", "Região Metropolitana de Uberlândia");

    // Geografia e Logística
    substituirTudo(s, "elevation", "Altitude média");
    substituirTudo(s, "area", "Área territorial");
    substituirTudo(s, "population density", "Densidade demográfica");
    substituirTudo(s, "(kilometers)", "quilômetros");
    substituirTudo(s, "kilometers", "quilômetros");
    substituirTudo(s, "meters", "metros");
    substituirTudo(s, "east-northeast", "a leste-nordeste");
    substituirTudo(s, "north-northeast", "a norte-nordeste");
    substituirTudo(s, "south-southeast", "a sul-sudeste");
    substituirTudo(s, "north-northwest", "a norte-noroeste");
    substituirTudo(s, "(straight-line distances between city center and airport)", "(Distância em linha reta entre o centro e o aeroporto)");
    substituirTudo(s, "(straight-line distances between city center and feature coordinates)", "(Distância em linha reta até a barragem)");
    substituirTudo(s, "(straight-line distance between city center and shore)", "(Distância em linha reta até a costa)");
    substituirTudo(s, "(straight-line distances between city centers)", "(Distâncias em linha reta entre centros)");
    substituirTudo(s, "Uberlandia Airport", "Aeroporto Ten. Cel. Aviador César Bombonato (UDI)");
    substituirTudo(s, "Emborcação Dam", "Represa de Emborcação (Usina Hidrelétrica)");
    substituirTudo(s, "dam", "Barragem");
    substituirTudo(s, "Atlantic Ocean", "Oceano Atlântico (Litoral)");

    // Datas
    substituirTudo(s, "Monday", "Segunda-feira");
    substituirTudo(s, "Tuesday", "Terça-feira");
    substituirTudo(s, "Wednesday", "Quarta-feira");
    substituirTudo(s, "Thursday", "Quinta-feira");
    substituirTudo(s, "Friday", "Sexta-feira");
    substituirTudo(s, "Saturday", "Sábado");
    substituirTudo(s, "Sunday", "Domingo");
    substituirTudo(s, "December", "Dezembro");
    substituirTudo(s, "January", "Janeiro");
    substituirTudo(s, "February", "Fevereiro");
    substituirTudo(s, "March", "Março");
    substituirTudo(s, "April", "Abril");
    substituirTudo(s, "May", "Maio");
    substituirTudo(s, "June", "Junho");
    substituirTudo(s, "July", "Julho");
    substituirTudo(s, "August", "Agosto");
    substituirTudo(s, "September", "Setembro");
    substituirTudo(s, "October", "Outubro");
    substituirTudo(s, "November", "Novembro");

    return s;
}

std::string traduzirPessoa(std::string p) {
    substituirTudo(p, "(soccer player)", "(Jogador de Futebol)");
    substituirTudo(p, "(athlete)", "(Atleta)");
    substituirTudo(p, "(politician)", "(Político)");
    substituirTudo(p, "(singer)", "(Cantor/Compositor)");
    substituirTudo(p, "(actor)", "(Ator)");
    substituirTudo(p, "(volleyball player)", "(Jogador de Vôlei)");
    return p;
}

// =========================================================================
// REQUISIÇÕES HTTPS NATIVAS (WINHTTP)
// =========================================================================
std::string httpGet(const std::wstring& host, const std::wstring& path) {
    std::string resposta;
    HINTERNET hSession = WinHttpOpen(L"UberlandiaIntelligencePro/4.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!hSession) return "";

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(),
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (hRequest) {
            WinHttpAddRequestHeaders(hRequest, L"User-Agent: UberlandiaIntelligencePro/4.0 (Windows C++)\r\n", -1L, WINHTTP_ADDREQ_FLAG_ADD);
            if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD dwSize = 0;
                do {
                    WinHttpQueryDataAvailable(hRequest, &dwSize);
                    if (dwSize > 0) {
                        std::vector<char> buffer(dwSize + 1, 0);
                        DWORD dwDownloaded = 0;
                        WinHttpReadData(hRequest, buffer.data(), dwSize, &dwDownloaded);
                        resposta.append(buffer.data(), dwDownloaded);
                    }
                } while (dwSize > 0);
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }
    WinHttpCloseHandle(hSession);
    return resposta;
}

// =========================================================================
// MÓDULO 1: INTEGRAÇÃO WOLFRAM|ALPHA (MULTI-CIDADE)
// =========================================================================
void sincronizarWolfram(const std::string& cidadeQuery) {
    dadosWolfram.clear();
    famososLocal.clear();

    std::string encoded = urlEncode(cidadeQuery);
    std::wstring path = L"/v2/query?input=" + utf8ToWide(encoded) + L"&format=plaintext&output=json&appid=L8G9PAL4G8";
    std::string json = httpGet(L"api.wolframalpha.com", path);

    size_t pos = 0;
    while ((pos = json.find("\"title\"", pos)) != std::string::npos) {
        size_t colon = json.find(':', pos + 7);
        if (colon == std::string::npos) break;
        size_t q1 = json.find('"', colon + 1);
        size_t q2 = json.find('"', q1 + 1);
        if (q1 == std::string::npos || q2 == std::string::npos) break;
        std::string titulo = json.substr(q1 + 1, q2 - q1 - 1);

        size_t ptPos = json.find("\"plaintext\"", q2);
        if (ptPos == std::string::npos) break;
        size_t ptColon = json.find(':', ptPos + 11);
        size_t v1 = json.find('"', ptColon + 1);
        size_t v2 = v1 + 1;
        while (v2 < json.size() && !(json[v2] == '"' && json[v2 - 1] != '\\')) v2++;

        std::string textoBruto = limparJson(json.substr(v1 + 1, v2 - v1 - 1));
        if (!textoBruto.empty() && dadosWolfram.find(titulo) == dadosWolfram.end()) {
            if (titulo.find("Notable people") != std::string::npos) {
                dadosWolfram["Notable people"] = textoBruto;
            } else {
                dadosWolfram[titulo] = traduzirTextoWolfram(textoBruto);
            }
        }
        pos = v2 + 1;
    }

    if (dadosWolfram.find("Input interpretation") != dadosWolfram.end()) {
        std::string interp = dadosWolfram["Input interpretation"];
        substituirTudo(interp, "• ", "");
        cidadeExibicao = utf8ToWide(interp);
    } else {
        cidadeExibicao = utf8ToWide(cidadeQuery);
    }

    if (dadosWolfram.find("Notable people") != dadosWolfram.end()) {
        std::string lista = dadosWolfram["Notable people"];
        size_t start = 0, end;
        while ((end = lista.find('\n', start)) != std::string::npos) {
            std::string nome = lista.substr(start, end - start);
            if (nome.size() > 3 && nome != "...") {
                famososLocal.push_back(traduzirPessoa(nome));
            }
            start = end + 1;
        }
    }

    if (!dadosWolfram.empty()) {
        statusSincronizacao = L"● Online | Sincronizado (" + cidadeExibicao + L")";
    } else {
        statusSincronizacao = L"▲ Falha na consulta — Verifique conexão ou nome da cidade";
    }
}

// =========================================================================
// MÓDULO 2: GEOCODIFICAÇÃO, ROTAS E CUSTOS DE TRANSPORTE
// =========================================================================
bool geocodificarEndereco(const std::string& endereco, double& lat, double& lon) {
    std::string busca = endereco;
    if (busca.find("Uberlandia") == std::string::npos && busca.find("Uberlândia") == std::string::npos) {
        busca += ", Uberlandia, Minas Gerais, Brasil";
    }
    std::wstring path = L"/search?q=" + utf8ToWide(urlEncode(busca)) + L"&format=json&limit=1";
    std::string resp = httpGet(L"nominatim.openstreetmap.org", path);

    size_t latPos = resp.find("\"lat\":\"");
    size_t lonPos = resp.find("\"lon\":\"");
    if (latPos == std::string::npos || lonPos == std::string::npos) return false;

    size_t latEnd = resp.find('"', latPos + 7);
    size_t lonEnd = resp.find('"', lonPos + 7);
    lat = std::stod(resp.substr(latPos + 7, latEnd - (latPos + 7)));
    lon = std::stod(resp.substr(lonPos + 7, lonEnd - (lonPos + 7)));
    return true;
}

std::string formatarDuracao(double segundos) {
    int totalMin = (int)std::round(segundos / 60.0);
    if (totalMin < 1) totalMin = 1;
    int horas = totalMin / 60;
    int mins = totalMin % 60;
    if (horas > 0) return std::to_string(horas) + "h " + std::to_string(mins) + "min";
    return std::to_string(mins) + " min";
}

std::string formatarReais(double valor) {
    std::ostringstream oss;
    oss << "R$ " << std::fixed << std::setprecision(2) << valor;
    std::string s = oss.str();
    substituirTudo(s, ".", ",");
    return s;
}

void calcularRotaCompleta(const std::string& origemTexto, const std::string& destinoNome, double destLat, double destLon, bool usarDestinoLivre, const std::string& destinoLivreTexto) {
    if (origemTexto.empty()) {
        resultadoRotaTexto = L"Digite um endereço ou bairro de partida (ex: Tibery, Uberlândia).";
        InvalidateRect(hMainWnd, NULL, TRUE);
        return;
    }

    resultadoRotaTexto = L"Calculando rotas e estimativas de custo...";
    InvalidateRect(hMainWnd, NULL, TRUE);
    UpdateWindow(hMainWnd);

    double origLat = 0, origLon = 0;
    if (!geocodificarEndereco(origemTexto, origLat, origLon)) {
        resultadoRotaTexto = L"Endereço de origem não localizado. Tente adicionar o bairro ou 'Uberlândia'.";
        InvalidateRect(hMainWnd, NULL, TRUE);
        return;
    }

    std::string nomeFinalDestino = destinoNome;
    if (usarDestinoLivre) {
        if (destinoLivreTexto.empty()) {
            resultadoRotaTexto = L"Digite um endereço de destino ou clique nos botões de atalho.";
            InvalidateRect(hMainWnd, NULL, TRUE);
            return;
        }
        if (!geocodificarEndereco(destinoLivreTexto, destLat, destLon)) {
            resultadoRotaTexto = L"Destino não localizado. Tente ser mais específico (ex: Parque do Sabiá, Uberlândia).";
            InvalidateRect(hMainWnd, NULL, TRUE);
            return;
        }
        nomeFinalDestino = destinoLivreTexto;
    }

    std::ostringstream pathStream;
    pathStream << "/route/v1/driving/" << std::fixed << std::setprecision(6)
               << origLon << "," << origLat << ";" << destLon << "," << destLat << "?overview=false";
    std::string resp = httpGet(L"router.project-osrm.org", utf8ToWide(pathStream.str()));

    size_t distPos = resp.find("\"distance\":");
    size_t durPos = resp.find("\"duration\":");

    double distMetros = 0.0;
    double durCarroSeg = 0.0;

    if (distPos != std::string::npos && durPos != std::string::npos) {
        distMetros = std::stod(resp.substr(distPos + 11));
        durCarroSeg = std::stod(resp.substr(durPos + 11));
    } else {
        double dLat = (destLat - origLat) * 111320.0;
        double dLon = (destLon - origLon) * 111320.0 * std::cos(origLat * 3.14159 / 180.0);
        distMetros = std::sqrt(dLat * dLat + dLon * dLon) * 1.28;
        durCarroSeg = distMetros / 11.1;
    }

    double distKm = distMetros / 1000.0;

    // Tempos por modal
    double durPeSeg = distMetros / 1.38;       // ~5,0 km/h
    double durBikeSeg = distMetros / 4.16;     // ~15,0 km/h
    double durMotoSeg = durCarroSeg * 0.82;    // ~18% mais ágil no trânsito urbano
    double durOnibusSeg = durCarroSeg * 1.75 + 480.0; // Paradas + espera

    // Estimativas de Custo (Referência Uberlândia-MG)
    double custoOnibus = (distKm <= 35.0) ? 4.50 : (distKm * 0.35); // Tarifa SIT Uberlândia R$ 4,50
    double custoUber = 5.50 + (distKm * 1.65) + ((durCarroSeg / 60.0) * 0.25); // Bandeirada + km + min
    double custoGasCarro = (distKm / 10.5) * 5.89; // Média 10,5 km/L a R$ 5,89
    double custoGasMoto = (distKm / 32.0) * 5.89;  // Média 32 km/L a R$ 5,89

    std::ostringstream out;
    out << "📍 Destino: " << nomeFinalDestino << " (" << std::fixed << std::setprecision(1) << distKm << " km pelas vias)\n\n"
        << "⏱️ TEMPO ESTIMADO POR TRANSPORTE:\n"
        << "• A pé: " << formatarDuracao(durPeSeg) << "   |   Bicicleta: " << formatarDuracao(durBikeSeg) << "\n"
        << "• Ônibus: " << formatarDuracao(durOnibusSeg) << " (" << formatarReais(custoOnibus) << ")\n"
        << "• Carro: " << formatarDuracao(durCarroSeg) << " (Combustível: " << formatarReais(custoGasCarro) << ")\n"
        << "• Moto: " << formatarDuracao(durMotoSeg) << " (Combustível: " << formatarReais(custoGasMoto) << ")\n"
        << "• App (Uber/99 est.): ~" << formatarReais(custoUber);

    ultimaRotaRelatorio = out.str();
    resultadoRotaTexto = utf8ToWide(ultimaRotaRelatorio);
    InvalidateRect(hMainWnd, NULL, TRUE);
}

// =========================================================================
// MÓDULO 3: QUIZ INTERATIVO COM PONTUAÇÃO
// =========================================================================
void gerarNovaPerguntaQuiz() {
    quizRespondido = false;
    feedbackQuiz = L"Selecione a resposta correta:";

    std::vector<PerguntaQuiz> banco = {
        { L"Qual é a altitude média oficial de Uberlândia-MG?", { L"880 metros", L"520 metros", L"1.140 metros" }, 0 },
        { L"Qual é a distância aproximada em linha reta de Uberlândia até o Oceano Atlântico?", { L"320 km", L"584 km", L"890 km" }, 1 },
        { L"Qual destas importantes represas fica a cerca de 59 km ao norte-nordeste de Uberlândia?", { L"Represa de Furnas", L"Represa de Três Marias", L"Represa de Emborcação" }, 2 },
        { L"Qual é a área territorial aproximada do município de Uberlândia?", { L"4.115,2 km²", L"1.850,0 km²", L"6.420,5 km²" }, 0 },
        { L"Qual destas personalidades nasceu em Uberlândia-MG?", { L"Milton Nascimento", L"Grande Otelo", L"Pelé" }, 1 },
        { L"Qual é a distância aproximada entre Uberlândia e Araguari?", { L"30 km", L"102 km", L"263 km" }, 0 }
    };

    // Adiciona pergunta dinâmica com personalidade real extraída do Wolfram|Alpha
    if (!famososLocal.empty()) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dist(0, (int)famososLocal.size() - 1);
        std::wstring famoso = utf8ToWide(famososLocal[dist(gen)]);

        PerguntaQuiz din;
        din.enunciado = L"Qual destas personalidades nasceu em " + cidadeExibicao + L"?";
        din.opcoes[0] = L"Machado de Assis (1839)";
        din.opcoes[1] = famoso;
        din.opcoes[2] = L"Santos Dumont (1873)";
        din.correta = 1;
        banco.push_back(din);
    }

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, (int)banco.size() - 1);
    quizAtual = banco[dist(gen)];

    SetWindowTextW(hBtnOpt1, quizAtual.opcoes[0].c_str());
    SetWindowTextW(hBtnOpt2, quizAtual.opcoes[1].c_str());
    SetWindowTextW(hBtnOpt3, quizAtual.opcoes[2].c_str());
    InvalidateRect(hMainWnd, NULL, TRUE);
}

void verificarRespostaQuiz(int escolha) {
    if (quizRespondido) return;
    quizRespondido = true;
    quizTotal++;
    if (escolha == quizAtual.correta) {
        quizAcertos++;
        feedbackQuiz = L"✅ Resposta Correta! (" + quizAtual.opcoes[quizAtual.correta] + L")";
    } else {
        feedbackQuiz = L"❌ Incorreto. A resposta certa é: " + quizAtual.opcoes[quizAtual.correta];
    }
    InvalidateRect(hMainWnd, NULL, TRUE);
}

// =========================================================================
// MÓDULO 4: CHAT BOT E EXPORTAÇÃO DE RELATÓRIO
// =========================================================================
void adicionarMensagemChat(const std::wstring& texto) {
    int len = GetWindowTextLengthW(hChatLog);
    SendMessageW(hChatLog, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    std::wstring formatado = texto + L"\r\n\r\n";
    substituirTudo(*(std::string*)&formatado, "", ""); // Apenas garante fluxo
    // Converte \n isolado para \r\n no controle EDIT do Windows
    std::wstring winText;
    for (size_t i = 0; i < formatado.size(); ++i) {
        if (formatado[i] == L'\n' && (i == 0 || formatado[i - 1] != L'\r')) {
            winText += L"\r\n";
        } else {
            winText += formatado[i];
        }
    }
    SendMessageW(hChatLog, EM_REPLACESEL, 0, (LPARAM)winText.c_str());
}

void processarComandoBot(const std::string& cmdRaw) {
    std::string cmd = cmdRaw;
    for (auto& c : cmd) c = (char)tolower((unsigned char)c);

    adicionarMensagemChat(L"Você: " + utf8ToWide(cmdRaw));

    std::string resp;
    if (cmd.find("clima") != std::string::npos) {
        resp = "🤖 [CLIMA EM TEMPO REAL - " + wideToUtf8(cidadeExibicao) + "]\n" +
               (dadosWolfram["Current weather"].empty() ? "Dados climáticos indisponíveis." : dadosWolfram["Current weather"]);
    } else if (cmd.find("info") != std::string::npos) {
        resp = "🤖 [DEMOGRAFIA E POPULAÇÃO]\n" +
               (dadosWolfram["Populations"].empty() ? "Dados populacionais indisponíveis." : dadosWolfram["Populations"]);
    } else if (cmd.find("aero") != std::string::npos) {
        resp = "🤖 [LOGÍSTICA E AEROPORTO]\n" +
               (dadosWolfram["Nearby airport"].empty() ? "Informação indisponível." : dadosWolfram["Nearby airport"]);
    } else if (cmd.find("geo") != std::string::npos) {
        resp = "🤖 [PROPRIEDADES GEOGRÁFICAS]\n" +
               (dadosWolfram["Geographic properties"].empty() ? "Informação indisponível." : dadosWolfram["Geographic properties"]);
    } else if (cmd.find("tudo") != std::string::npos) {
        resp = "🤖 [RELATÓRIO CONSOLIDADO - " + wideToUtf8(cidadeExibicao) + "]\n"
               "--- Clima ---\n" + dadosWolfram["Current weather"] + "\n"
               "--- População ---\n" + dadosWolfram["Populations"] + "\n"
               "--- Geografia ---\n" + dadosWolfram["Geographic properties"] + "\n"
               "--- Aeroporto ---\n" + dadosWolfram["Nearby airport"];
    } else {
        resp = "🤖 Comandos disponíveis: /clima, /info, /aeroporto, /geo ou /tudo.";
    }
    adicionarMensagemChat(utf8ToWide(resp));
}

void exportarRelatorioTxt() {
    std::ofstream arq("Relatorio_Inteligencia_Urbana.txt");
    if (!arq.is_open()) {
        MessageBoxW(hMainWnd, L"Não foi possível criar o arquivo de relatório.", L"Erro", MB_ICONERROR);
        return;
    }
    arq << "=========================================================\n";
    arq << " CENTRAL DE INTELIGENCIA URBANA - RELATORIO COMPLETO\n";
    arq << " Cidade Consultada: " << wideToUtf8(cidadeExibicao) << "\n";
    arq << "=========================================================\n\n";
    arq << "[CLIMA ATUAL]\n" << dadosWolfram["Current weather"] << "\n\n";
    arq << "[POPULACAO E DEMOGRAFIA]\n" << dadosWolfram["Populations"] << "\n\n";
    arq << "[PROPRIEDADES GEOGRAFICAS]\n" << dadosWolfram["Geographic properties"] << "\n\n";
    arq << "[AEROPORTO E PONTOS PROXIMOS]\n" << dadosWolfram["Nearby airport"] << "\n" << dadosWolfram["Nearby feature"] << "\n\n";
    arq << "[ULTIMA ROTA E CUSTOS CALCULADOS]\n" << ultimaRotaRelatorio << "\n\n";
    arq << "[PONTUACAO NO QUIZ]\n" << quizAcertos << " acertos de " << quizTotal << " perguntas.\n";
    arq.close();

    MessageBoxW(hMainWnd, L"Relatório salvo com sucesso como 'Relatorio_Inteligencia_Urbana.txt' na pasta do programa!", L"Exportação Concluída", MB_ICONINFORMATION);
}

// =========================================================================
// DESENHO GRÁFICO NATIVO DA JANELA (CARDS, TEXTOS E GRÁFICOS)
// =========================================================================
void desenharCard(HDC hdc, int x, int y, int w, int h, const std::wstring& titulo) {
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, hBrushCard);
    HPEN penBorder = CreatePen(PS_SOLID, 1, RGB(51, 65, 85));
    HPEN oldPen = (HPEN)SelectObject(hdc, penBorder);

    RoundRect(hdc, x, y, x + w, y + h, 12, 12);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(56, 189, 248));
    SelectObject(hdc, hFontCardTitle);
    TextOutW(hdc, x + 18, y + 14, titulo.c_str(), (int)titulo.size());

    HPEN penLine = CreatePen(PS_SOLID, 1, RGB(51, 65, 85));
    SelectObject(hdc, penLine);
    MoveToEx(hdc, x + 18, y + 40, NULL);
    LineTo(hdc, x + w - 18, y + 40);

    DeleteObject(penLine);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(penBorder);
}

void desenharTextoMultilinha(HDC hdc, const std::wstring& texto, int x, int y, int w, int h, COLORREF cor, HFONT fonte) {
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, cor);
    SelectObject(hdc, fonte);
    RECT rc = { x, y, x + w, y + h };
    DrawTextW(hdc, texto.c_str(), -1, &rc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
}

void desenharGraficoRegional(HDC hdc, int x, int y, int w, int h) {
    struct Barra { std::wstring cidade; double valor; std::wstring label; COLORREF cor; };
    std::vector<Barra> barras;
    double maxVal = 1.0;

    if (modoGrafico == 0) { // População (milhares)
        barras = {
            { L"Uberlândia", 713.2, L"713 mil", RGB(56, 189, 248) },
            { L"Uberaba", 315.4, L"315 mil", RGB(100, 116, 139) },
            { L"Araguari", 99.4, L"99 mil", RGB(148, 163, 184) },
            { L"Goiânia", 1257.0, L"1.257 mil", RGB(2, 132, 199) }
        };
        maxVal = 1350.0;
    } else if (modoGrafico == 1) { // Distância Rodoviária (km)
        barras = {
            { L"Araguari", 38.0, L"38 km", RGB(56, 189, 248) },
            { L"Uberaba", 108.0, L"108 km", RGB(14, 165, 233) },
            { L"Goiânia", 345.0, L"345 km", RGB(2, 132, 199) },
            { L"Brasília", 435.0, L"435 km", RGB(100, 116, 139) }
        };
        maxVal = 480.0;
    } else { // Densidade Demográfica (hab/km²)
        barras = {
            { L"Uberlândia", 173.3, L"173/km²", RGB(56, 189, 248) },
            { L"Uberaba", 69.7, L"70/km²", RGB(100, 116, 139) },
            { L"Araguari", 36.4, L"36/km²", RGB(148, 163, 184) },
            { L"Goiânia", 1724.0, L"1.724/km²", RGB(2, 132, 199) }
        };
        maxVal = 1850.0;
    }

    int baseLineY = y + h - 30;
    int maxBarH = h - 60;
    int colWidth = (w - 30) / (int)barras.size();

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, hFontSmall);

    for (size_t i = 0; i < barras.size(); ++i) {
        int bx = x + 15 + (int)i * colWidth + 12;
        int bw = colWidth - 24;
        int bh = (int)((barras[i].valor / maxVal) * maxBarH);
        if (bh < 6) bh = 6;
        int by = baseLineY - bh;

        HBRUSH br = CreateSolidBrush(barras[i].cor);
        RECT rcBar = { bx, by, bx + bw, baseLineY };
        FillRect(hdc, &rcBar, br);
        DeleteObject(br);

        SetTextColor(hdc, RGB(226, 232, 240));
        TextOutW(hdc, bx, by - 18, barras[i].label.c_str(), (int)barras[i].label.size());

        SetTextColor(hdc, RGB(148, 163, 184));
        TextOutW(hdc, bx, baseLineY + 6, barras[i].cidade.c_str(), (int)barras[i].cidade.size());
    }
}

// =========================================================================
// PROCEDIMENTO DA JANELA PRINCIPAL (WIN32)
// =========================================================================
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        hFontTitle     = CreateFontW(26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        hFontSub       = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        hFontCardTitle = CreateFontW(18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        hFontBody      = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        hFontBold      = CreateFontW(15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        hFontSmall     = CreateFontW(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

        hBrushBg    = CreateSolidBrush(RGB(15, 23, 42));
        hBrushCard  = CreateSolidBrush(RGB(30, 41, 59));
        hBrushInput = CreateSolidBrush(RGB(15, 23, 42));

        // Cabeçalho: Busca Multi-Cidade & Exportar
        hEditCidade = CreateWindowW(L"EDIT", L"Uberlandia", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 740, 22, 180, 30, hwnd, (HMENU)ID_EDIT_CIDADE, NULL, NULL);
        SendMessageW(hEditCidade, WM_SETFONT, (WPARAM)hFontBody, TRUE);

        HWND btnCid = CreateWindowW(L"BUTTON", L"🔍 Consultar Cidade", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 930, 22, 155, 30, hwnd, (HMENU)ID_BTN_BUSCAR_CID, NULL, NULL);
        SendMessageW(btnCid, WM_SETFONT, (WPARAM)hFontBold, TRUE);

        HWND btnExp = CreateWindowW(L"BUTTON", L"📄 Exportar .TXT", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 1095, 22, 145, 30, hwnd, (HMENU)ID_BTN_EXPORTAR, NULL, NULL);
        SendMessageW(btnExp, WM_SETFONT, (WPARAM)hFontBold, TRUE);

        // Card 1 (Esquerda Superior): Bot de Clima & Informações
        int c1x = 20, c1y = 85;
        HWND b1 = CreateWindowW(L"BUTTON", L"/clima", WS_CHILD | WS_VISIBLE, c1x + 18, c1y + 52, 62, 26, hwnd, (HMENU)ID_BTN_CMD_CLIMA, NULL, NULL);
        HWND b2 = CreateWindowW(L"BUTTON", L"/info", WS_CHILD | WS_VISIBLE, c1x + 86, c1y + 52, 56, 26, hwnd, (HMENU)ID_BTN_CMD_INFO, NULL, NULL);
        HWND b3 = CreateWindowW(L"BUTTON", L"/aeroporto", WS_CHILD | WS_VISIBLE, c1x + 148, c1y + 52, 82, 26, hwnd, (HMENU)ID_BTN_CMD_AERO, NULL, NULL);
        HWND b4 = CreateWindowW(L"BUTTON", L"/geo", WS_CHILD | WS_VISIBLE, c1x + 236, c1y + 52, 54, 26, hwnd, (HMENU)ID_BTN_CMD_GEO, NULL, NULL);
        HWND b5 = CreateWindowW(L"BUTTON", L"/tudo", WS_CHILD | WS_VISIBLE, c1x + 296, c1y + 52, 66, 26, hwnd, (HMENU)ID_BTN_CMD_TUDO, NULL, NULL);
        SendMessageW(b1, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(b2, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(b3, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(b4, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(b5, WM_SETFONT, (WPARAM)hFontSmall, TRUE);

        hChatLog = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, c1x + 18, c1y + 88, 344, 210, hwnd, (HMENU)ID_CHAT_LOG, NULL, NULL);
        SendMessageW(hChatLog, WM_SETFONT, (WPARAM)hFontBody, TRUE);

        hChatInput = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, c1x + 18, c1y + 308, 255, 28, hwnd, (HMENU)ID_CHAT_INPUT, NULL, NULL);
        SendMessageW(hChatInput, WM_SETFONT, (WPARAM)hFontBody, TRUE);

        HWND btnSend = CreateWindowW(L"BUTTON", L"Enviar", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, c1x + 280, c1y + 308, 82, 28, hwnd, (HMENU)ID_BTN_SEND, NULL, NULL);
        SendMessageW(btnSend, WM_SETFONT, (WPARAM)hFontBold, TRUE);

        // Card 2 (Centro Superior): Assistente de Viagem, Rotas & Custos
        int c2x = 420, c2y = 85;
        hEditOrigem = CreateWindowW(L"EDIT", L"Tibery, Uberlândia", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, c2x + 18, c2y + 68, 384, 26, hwnd, (HMENU)ID_EDIT_ORIGEM, NULL, NULL);
        SendMessageW(hEditOrigem, WM_SETFONT, (WPARAM)hFontBody, TRUE);

        hEditDestino = CreateWindowW(L"EDIT", L"Center Shopping, Uberlândia", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, c2x + 18, c2y + 118, 280, 26, hwnd, (HMENU)ID_EDIT_DESTINO, NULL, NULL);
        SendMessageW(hEditDestino, WM_SETFONT, (WPARAM)hFontBody, TRUE);

        HWND btnRotaLivre = CreateWindowW(L"BUTTON", L"Calcular Rota", WS_CHILD | WS_VISIBLE, c2x + 304, c2y + 118, 98, 26, hwnd, (HMENU)ID_BTN_ROTA_LIVRE, NULL, NULL);
        SendMessageW(btnRotaLivre, WM_SETFONT, (WPARAM)hFontSmall, TRUE);

        HWND btnAero = CreateWindowW(L"BUTTON", L"✈ Aeroporto UDI", WS_CHILD | WS_VISIBLE, c2x + 18, c2y + 152, 92, 26, hwnd, (HMENU)ID_BTN_ROTA_AERO, NULL, NULL);
        HWND btnRep = CreateWindowW(L"BUTTON", L"🌊 Represa", WS_CHILD | WS_VISIBLE, c2x + 115, c2y + 152, 92, 26, hwnd, (HMENU)ID_BTN_ROTA_REPRESA, NULL, NULL);
        HWND btnParq = CreateWindowW(L"BUTTON", L"🌳 Pq. Sabiá", WS_CHILD | WS_VISIBLE, c2x + 212, c2y + 152, 92, 26, hwnd, (HMENU)ID_BTN_ROTA_PARQUE, NULL, NULL);
        HWND btnUfu = CreateWindowW(L"BUTTON", L"🎓 UFU", WS_CHILD | WS_VISIBLE, c2x + 309, c2y + 152, 93, 26, hwnd, (HMENU)ID_BTN_ROTA_UFU, NULL, NULL);
        SendMessageW(btnAero, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(btnRep, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(btnParq, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(btnUfu, WM_SETFONT, (WPARAM)hFontSmall, TRUE);

        // Card 3 (Direita Superior): Gráfico Regional Interativo
        int c3x = 860, c3y = 85;
        HWND btnG1 = CreateWindowW(L"BUTTON", L"População", WS_CHILD | WS_VISIBLE, c3x + 18, c3y + 50, 110, 26, hwnd, (HMENU)ID_BTN_GRAF_POP, NULL, NULL);
        HWND btnG2 = CreateWindowW(L"BUTTON", L"Distância (km)", WS_CHILD | WS_VISIBLE, c3x + 135, c3y + 50, 115, 26, hwnd, (HMENU)ID_BTN_GRAF_DIST, NULL, NULL);
        HWND btnG3 = CreateWindowW(L"BUTTON", L"Densidade", WS_CHILD | WS_VISIBLE, c3x + 257, c3y + 50, 105, 26, hwnd, (HMENU)ID_BTN_GRAF_DENS, NULL, NULL);
        SendMessageW(btnG1, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(btnG2, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(btnG3, WM_SETFONT, (WPARAM)hFontSmall, TRUE);

        // Card 4 (Esquerda Inferior): Quiz Pontuado
        int c4x = 20, c4y = 455;
        hBtnOpt1 = CreateWindowW(L"BUTTON", L"Alternativa A", WS_CHILD | WS_VISIBLE, c4x + 18, c4y + 92, 344, 28, hwnd, (HMENU)ID_BTN_QUIZ_OPT1, NULL, NULL);
        hBtnOpt2 = CreateWindowW(L"BUTTON", L"Alternativa B", WS_CHILD | WS_VISIBLE, c4x + 18, c4y + 126, 344, 28, hwnd, (HMENU)ID_BTN_QUIZ_OPT2, NULL, NULL);
        hBtnOpt3 = CreateWindowW(L"BUTTON", L"Alternativa C", WS_CHILD | WS_VISIBLE, c4x + 18, c4y + 160, 344, 28, hwnd, (HMENU)ID_BTN_QUIZ_OPT3, NULL, NULL);
        HWND btnNext = CreateWindowW(L"BUTTON", L"🎲 Próxima Pergunta", WS_CHILD | WS_VISIBLE, c4x + 222, c4y + 225, 140, 28, hwnd, (HMENU)ID_BTN_QUIZ_NEXT, NULL, NULL);

        SendMessageW(hBtnOpt1, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(hBtnOpt2, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(hBtnOpt3, WM_SETFONT, (WPARAM)hFontSmall, TRUE);
        SendMessageW(btnNext, WM_SETFONT, (WPARAM)hFontBold, TRUE);

        adicionarMensagemChat(L"🤖 Bot Urbano: Bem-vindo à Central Pro! Todos os módulos (Clima, Rotas com Custos, Multi-Cidade e Quiz) estão ativos.");
        gerarNovaPerguntaQuiz();
        break;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == ID_BTN_BUSCAR_CID) {
            wchar_t buf[128];
            GetWindowTextW(hEditCidade, buf, 128);
            std::string novaCid = wideToUtf8(buf);
            if (!novaCid.empty()) {
                statusSincronizacao = L"↻ Consultando Wolfram|Alpha...";
                InvalidateRect(hwnd, NULL, TRUE);
                UpdateWindow(hwnd);
                cidadeAtual = novaCid;
                sincronizarWolfram(cidadeAtual);
                gerarNovaPerguntaQuiz();
                adicionarMensagemChat(L"🤖 Dados atualizados para: " + cidadeExibicao);
                InvalidateRect(hwnd, NULL, TRUE);
            }
        }
        else if (id == ID_BTN_EXPORTAR) { exportarRelatorioTxt(); }
        else if (id == ID_BTN_CMD_CLIMA) { processarComandoBot("/clima"); }
        else if (id == ID_BTN_CMD_INFO) { processarComandoBot("/info"); }
        else if (id == ID_BTN_CMD_AERO) { processarComandoBot("/aeroporto"); }
        else if (id == ID_BTN_CMD_GEO) { processarComandoBot("/geo"); }
        else if (id == ID_BTN_CMD_TUDO) { processarComandoBot("/tudo"); }
        else if (id == ID_BTN_SEND) {
            wchar_t buf[256];
            GetWindowTextW(hChatInput, buf, 256);
            std::string texto = wideToUtf8(buf);
            if (!texto.empty()) {
                SetWindowTextW(hChatInput, L"");
                processarComandoBot(texto);
            }
        }
        else if (id == ID_BTN_ROTA_LIVRE || id == ID_BTN_ROTA_AERO || id == ID_BTN_ROTA_REPRESA || id == ID_BTN_ROTA_PARQUE || id == ID_BTN_ROTA_UFU) {
            wchar_t bufOrig[256], bufDest[256];
            GetWindowTextW(hEditOrigem, bufOrig, 256);
            GetWindowTextW(hEditDestino, bufDest, 256);
            std::string orig = wideToUtf8(bufOrig);
            std::string destLivre = wideToUtf8(bufDest);

            if (id == ID_BTN_ROTA_LIVRE) {
                calcularRotaCompleta(orig, destLivre, 0, 0, true, destLivre);
            } else if (id == ID_BTN_ROTA_AERO) {
                calcularRotaCompleta(orig, "Aeroporto de Uberlândia (UDI)", -18.8836, -48.2256, false, "");
            } else if (id == ID_BTN_ROTA_REPRESA) {
                calcularRotaCompleta(orig, "Represa de Emborcação", -18.4525, -47.9881, false, "");
            } else if (id == ID_BTN_ROTA_PARQUE) {
                calcularRotaCompleta(orig, "Parque do Sabiá", -18.9128, -48.2336, false, "");
            } else if (id == ID_BTN_ROTA_UFU) {
                calcularRotaCompleta(orig, "UFU - Campus Santa Mônica", -18.9186, -48.2581, false, "");
            }
        }
        else if (id == ID_BTN_GRAF_POP) { modoGrafico = 0; InvalidateRect(hwnd, NULL, TRUE); }
        else if (id == ID_BTN_GRAF_DIST) { modoGrafico = 1; InvalidateRect(hwnd, NULL, TRUE); }
        else if (id == ID_BTN_GRAF_DENS) { modoGrafico = 2; InvalidateRect(hwnd, NULL, TRUE); }
        else if (id == ID_BTN_QUIZ_OPT1) { verificarRespostaQuiz(0); }
        else if (id == ID_BTN_QUIZ_OPT2) { verificarRespostaQuiz(1); }
        else if (id == ID_BTN_QUIZ_OPT3) { verificarRespostaQuiz(2); }
        else if (id == ID_BTN_QUIZ_NEXT) { gerarNovaPerguntaQuiz(); }
        break;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HDC hdcStatic = (HDC)wParam;
        SetTextColor(hdcStatic, RGB(241, 245, 249));
        SetBkColor(hdcStatic, RGB(15, 23, 42));
        return (INT_PTR)hBrushInput;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        RECT rcClient;
        GetClientRect(hwnd, &rcClient);
        FillRect(hdc, &rcClient, hBrushBg);

        // Cabeçalho Principal
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, hFontTitle);
        SetTextColor(hdc, RGB(56, 189, 248));
        std::wstring tituloTopo = L"Central de Inteligência Urbana • " + cidadeExibicao;
        TextOutW(hdc, 22, 16, tituloTopo.c_str(), (int)tituloTopo.size());

        SelectObject(hdc, hFontSmall);
        SetTextColor(hdc, RGB(148, 163, 184));
        TextOutW(hdc, 24, 48, L"Aplicativo Desktop Nativo C++ | Wolfram|Alpha + OpenStreetMap + OSRM", 68);

        SetTextColor(hdc, RGB(52, 211, 153));
        TextOutW(hdc, 490, 28, statusSincronizacao.c_str(), (int)statusSincronizacao.size());

        // Desenha os 5 Cards Principais
        desenharCard(hdc, 20, 85, 380, 350, L"🤖 Bot de Clima & Informações");
        desenharCard(hdc, 420, 85, 420, 350, L"🧭 Assistente de Viagem, Rotas & Custos");
        desenharCard(hdc, 860, 85, 380, 350, L"📊 Análise Regional Comparativa");

        std::wstring tituloQuiz = L"🎯 Quiz Urbano (Placar: " + std::to_wstring(quizAcertos) + L"/" + std::to_wstring(quizTotal) + L")";
        desenharCard(hdc, 20, 455, 380, 270, tituloQuiz);
        desenharCard(hdc, 420, 455, 820, 270, L"🌐 Painel Climático, Demográfico & Geográfico Detalhado");

        // Labels internos do Card 2 (Rotas)
        desenharTextoMultilinha(hdc, L"ORIGEM (SEU ENDEREÇO):", 438, 134, 380, 20, RGB(148, 163, 184), hFontSmall);
        desenharTextoMultilinha(hdc, L"DESTINO PERSONALIZADO OU ATALHOS:", 438, 184, 380, 20, RGB(148, 163, 184), hFontSmall);
        desenharTextoMultilinha(hdc, resultadoRotaTexto, 438, 272, 384, 150, RGB(226, 232, 240), hFontBody);

        // Gráfico Regional no Card 3
        desenharGraficoRegional(hdc, 875, 170, 350, 245);

        // Conteúdo do Quiz no Card 4
        desenharTextoMultilinha(hdc, quizAtual.enunciado, 38, 505, 344, 38, RGB(248, 250, 252), hFontBold);
        desenharTextoMultilinha(hdc, feedbackQuiz, 38, 650, 344, 30, RGB(56, 189, 248), hFontSmall);

        // Conteúdo Detalhado do Card 5 (3 Colunas: Clima/Hora | População | Geografia/Aeroporto)
        std::wstring colClima = L"CLIMA & HORA LOCAL:\n" +
            utf8ToWide(dadosWolfram["Current weather"].empty() ? "Indisponível" : dadosWolfram["Current weather"]) + L"\n\n" +
            utf8ToWide(dadosWolfram["Current local time"]);

        std::wstring colPop = L"ESTATÍSTICAS POPULACIONAIS:\n" +
            utf8ToWide(dadosWolfram["Populations"].empty() ? "Indisponível" : dadosWolfram["Populations"]);

        std::wstring colGeo = L"GEOGRAFIA, AEROPORTO & LITORAL:\n" +
            utf8ToWide(dadosWolfram["Geographic properties"]) + L"\n\n" +
            utf8ToWide(dadosWolfram["Nearby airport"]) + L"\n" +
            utf8ToWide(dadosWolfram["Nearest sea"]);

        desenharTextoMultilinha(hdc, colClima, 438, 505, 250, 205, RGB(203, 213, 225), hFontSmall);
        desenharTextoMultilinha(hdc, colPop,   702, 505, 250, 205, RGB(203, 213, 225), hFontSmall);
        desenharTextoMultilinha(hdc, colGeo,   966, 505, 255, 205, RGB(203, 213, 225), hFontSmall);

        EndPaint(hwnd, &ps);
        break;
    }

    case WM_DESTROY:
        DeleteObject(hFontTitle); DeleteObject(hFontSub); DeleteObject(hFontCardTitle);
        DeleteObject(hFontBody); DeleteObject(hFontBold); DeleteObject(hFontSmall);
        DeleteObject(hBrushBg); DeleteObject(hBrushCard); DeleteObject(hBrushInput);
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    sincronizarWolfram(cidadeAtual);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"UberlandiaIntelligenceProClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    hMainWnd = CreateWindowW(
        L"UberlandiaIntelligenceProClass",
        L"Central de Inteligência Urbana Pro • Desktop C++",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 1275, 780,
        NULL, NULL, hInstance, NULL
    );

    ShowWindow(hMainWnd, nCmdShow);
    UpdateWindow(hMainWnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
