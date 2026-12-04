## 📸 Captura de Tela

Veja a Central de Inteligência Urbana em execução:

![Central de Inteligência Urbana - Aplicativo em execução](Captura%20de%20tela%202026-12-04%20134931.png)


# Central de Inteligência Urbana

Aplicação desktop desenvolvida em C++17 para consulta de informações geográficas, climáticas e demográficas, além de cálculo de rotas e análise de dados entre cidades.

O projeto utiliza recursos nativos do Windows para interface gráfica, comunicação HTTP e renderização, sem depender de frameworks externos.

## Funcionalidades

### Consulta de cidades
- Pesquisa de cidades brasileiras e internacionais.
- Consulta de informações climáticas.
- Temperatura, sensação térmica e umidade.
- Dados geográficos e demográficos.
- Informações sobre fuso horário, altitude e área territorial.

Os dados são obtidos por meio da API Wolfram|Alpha.

### Rotas e deslocamentos
Integração com OpenStreetMap e OSRM para localização de endereços e cálculo de rotas.

O sistema permite consultar:
- Distância entre origem e destino.
- Tempo estimado de deslocamento.
- Estimativa de gastos com transporte.
- Comparação entre diferentes meios de locomoção.

Modais disponíveis:
- Caminhada
- Bicicleta
- Ônibus
- Carro
- Moto
- Aplicativo de transporte

O projeto também possui atalhos para alguns pontos de referência de Uberlândia, como o Aeroporto, Parque do Sabiá, UFU e Represa de Emborcação.

### Dashboard
Interface gráfica com gráficos comparativos desenvolvidos utilizando Windows GDI.

É possível visualizar e alternar entre:
- População.
- Distância rodoviária.
- Densidade demográfica.

### Assistente de comandos
O aplicativo possui um painel de comandos para consultar informações sem precisar navegar por todas as opções da interface.

Comandos disponíveis:

| Comando | Descrição |
|---|---|
| `/clima` | Consulta climática |
| `/info` | Informações da cidade |
| `/aeroporto` | Consulta relacionada ao aeroporto |
| `/geo` | Informações geográficas |
| `/tudo` | Consulta consolidada |

Também é possível gerar relatórios em formato TXT.

### Quiz
Módulo interativo com perguntas relacionadas a personalidades associadas à cidade consultada. Possui alternativas e sistema de pontuação.

## Tecnologias utilizadas

| Tecnologia | Utilização |
|---|---|
| C++17 | Desenvolvimento principal |
| Win32 API | Interface gráfica |
| Windows GDI | Desenho e gráficos |
| WinHTTP | Comunicação HTTPS |
| Wolfram|Alpha | Consulta de informações |
| OpenStreetMap | Geocodificação |
| OSRM | Cálculo de rotas |

## Compilação

### Requisitos
- Windows 10 ou superior.
- MinGW-w64 ou Visual Studio.
- Compilador com suporte a C++17.
- Chave de acesso da API Wolfram|Alpha.

### Configuração

Configure sua chave de API no arquivo `uberlandia_hub_pro.cpp`:

```cpp
const std::wstring APP_ID = L"SEU_APP_ID";
```

Não publique sua chave de API em repositórios públicos.

### Compilação com MinGW

```bash
g++ uberlandia_hub_pro.cpp -o UberlandiaHubPro.exe -mwindows -lwinhttp -lgdi32 -luser32 -std=c++17
```

### Execução

```cmd
UberlandiaHubPro.exe
```

## Estrutura do projeto

```text
central-inteligencia-urbana/
│
├── ciu.cpp
├── README.md
└── .gitignore
```

## Licença

Este projeto está disponibilizado sob a licença MIT.
