#include "SoftHeap.h"
#include "Snapshot.h"
#include <iostream>
#include <string>
#include <vector>

using namespace std;

int main() {
    vector<string> log;

    //  EJEMPLO 1: Estructura del árbol (ε = 0.03125, T = 5)

    {
        Node::resetIds(); Item::resetIds();
        SoftHeap sh(0.03125); // T = ceil(log2(32)) = 5
        SnapshotLogger snap(1, "Estructura del arbol (epsilon=0.03, threshold=5)", log);

        snap.nextStep();
        snap.capture(sh, "Estado inicial: heap vacio");

        int keys[] = {10, 4, 7, 2, 8, 13, 1, 6};

        for (int k : keys) {
            // Observador: captura el estado en cada fase interna
            sh.setObserver([&](const string& event) {
                if (event == "post_insert_pre_combine") {
                    snap.nextStep();
                    snap.capture(sh,
                        "Hoja insertada (clave " + to_string(k) +
                        "). Antes de consolidar.",
                        "insert", true, "insert");
                }
                else if (event == "post_link_pre_sift") {
                    snap.nextStep();
                    snap.capture(sh,
                        "Link: nuevo nodo interno creado (pre-sift). "
                        "Hijos visibles como sub-arboles.",
                        "link", true, "combine");
                }
                else if (event == "post_combine") {
                    snap.nextStep();
                    snap.capture(sh,
                        "Combine completado. Sift movio items de hijo a padre.",
                        "combine", false, "combine");
                }
            });

            sh.insert(k, k);
            sh.clearObserver();

            snap.nextStep();
            snap.capture(sh,
                "Estado estable tras insertar " + to_string(k),
                "insert");
        }

        // findMin
        auto [ck, rk] = sh.findMin();
        snap.nextStep();
        snap.capture(sh,
            "findMin: ckey=" + to_string(ck) +
            ", real=" + to_string(rk) +
            (ck > rk ? " [CORROMPIDO]" : " [limpio]"),
            "findmin");

        // deleteMin x3 con intermedios
        for (int i = 0; i < 3; i++) {
            sh.setObserver([&](const string& event) {
                if (event == "pre_sift") {
                    snap.nextStep();
                    snap.capture(sh,
                        "Nodo raiz quedo vacio. Pre-sift: estructura actual.",
                        "sift", true, "sift");
                }
                else if (event == "post_sift") {
                    snap.nextStep();
                    snap.capture(sh,
                        "Post-sift: items recolectados de hijos.",
                        "sift", false, "sift");
                }
            });

            auto [dck, drk, drv, did] = sh.deleteMin();
            sh.clearObserver();

            snap.nextStep();
            snap.capture(sh,
                "deleteMin #" + to_string(i+1) +
                ": ckey=" + to_string(dck) +
                ", real=" + to_string(drk) +
                ", vertex=" + to_string(drv) +
                (dck > drk ? " [CORROMPIDO]" : " [limpio]"),
                "deletemin", false, "delete");
        }
    }

    //  EJEMPLO 2: Mecanismo de corrupción (ε = 0.25, T = 2)

    {
        Node::resetIds(); Item::resetIds();
        SoftHeap sh(0.25); // T = 2
        SnapshotLogger snap(2, "Mecanismo de corrupcion (epsilon=0.25, threshold=2)", log);

        snap.nextStep();
        snap.capture(sh, "Estado inicial (epsilon=0.25, T=2). "
                         "Nodos de rango > 2 haran double sift.");

        int keys[] = {15, 3, 22, 8, 1, 19, 11, 5};

        for (int k : keys) {
            sh.setObserver([&](const string& event) {
                if (event == "post_insert_pre_combine") {
                    snap.nextStep();
                    snap.capture(sh,
                        "Hoja " + to_string(k) + " insertada, pre-combine.",
                        "insert", true, "insert");
                }
                else if (event == "post_link_pre_sift") {
                    snap.nextStep();
                    snap.capture(sh,
                        "Link creado. Pre-sift: arbol con hijos intactos.",
                        "link", true, "combine");
                }
                else if (event == "pre_sift_round2") {
                    snap.nextStep();
                    snap.capture(sh,
                        ">>> DOUBLE SIFT: ronda 2 inicia. "
                        "ckey puede subir y corromper items previos!",
                        "sift", true, "sift");
                }
                else if (event == "post_sift_round2") {
                    snap.nextStep();
                    snap.capture(sh,
                        ">>> DOUBLE SIFT completado. "
                        "Items de ronda 1 ahora tienen ckey mayor: CORROMPIDOS.",
                        "sift", false, "sift");
                }
                else if (event == "post_combine") {
                    snap.nextStep();
                    snap.capture(sh,
                        "Combine completado.",
                        "combine", false, "none");
                }
            });

            sh.insert(k, k);
            sh.clearObserver();

            snap.nextStep();
            snap.capture(sh,
                "Tras insertar " + to_string(k) + ". Verificar items [C].",
                "insert");
        }

        snap.nextStep();
        snap.capture(sh, "8 elementos insertados. Items con [C] = corrompidos.");

        // Extraer para ver el efecto
        for (int i = 0; i < 4; i++) {
            auto [ck, rk, rv, id] = sh.deleteMin();
            snap.nextStep();
            string desc = "deleteMin #" + to_string(i+1) +
                          ": ckey=" + to_string(ck) +
                          ", real=" + to_string(rk);
            if (ck > rk) desc += " [CORROMPIDO: extraido fuera de orden!]";
            else         desc += " [limpio]";
            snap.capture(sh, desc, "deletemin", false, "delete");
        }

        snap.nextStep();
        snap.capture(sh, "Estado final tras 4 extracciones.");
    }

    //  EJEMPLO 3: Operación Meld (ε = 0.125, T = 3)
    
    {
        Node::resetIds(); Item::resetIds();
        SoftHeap sh1(0.125); // T = 3
        SoftHeap sh2(0.125);
        SnapshotLogger snap(3, "Operacion Meld (epsilon=0.125, threshold=3)", log);

        // Construir Heap 1
        snap.nextStep();
        snap.capture(sh1, "Heap 1 vacio");

        for (int k : {20, 5, 12, 17}) {
            sh1.insert(k, k);
            snap.nextStep();
            snap.capture(sh1, "Heap1: insertar " + to_string(k), "insert");
        }

        // Construir Heap 2 (sin logging, solo resultado)
        for (int k : {15, 3, 8, 25}) {
            sh2.insert(k, k);
        }

        snap.nextStep();
        snap.capture(sh1, "Heap 1 tiene {20,5,12,17}. Heap 2 tiene {15,3,8,25}.");

        // Capturar estado pre-meld
        sh1.setObserver([&](const string& event) {
            if (event == "post_meld_pre_combine") {
                snap.nextStep();
                snap.capture(sh1,
                    "Post-intercalado: listas de raices fusionadas por rango. "
                    "Pre-combine.",
                    "meld", true, "meld");
            }
            else if (event == "post_link_pre_sift") {
                snap.nextStep();
                snap.capture(sh1,
                    "Meld: link de arboles del mismo rango (pre-sift).",
                    "link", true, "combine");
            }
            else if (event == "post_combine") {
                snap.nextStep();
                snap.capture(sh1,
                    "Meld: combine completado.",
                    "combine", false, "none");
            }
        });

        sh1.meld(sh2);
        sh1.clearObserver();

        snap.nextStep();
        snap.capture(sh1, "Meld completado: 8 elementos en un solo heap.", "meld");

        // Extraer todos
        while (!sh1.isEmpty()) {
            auto [ck, rk, rv, id] = sh1.deleteMin();
            snap.nextStep();
            snap.capture(sh1,
                "deleteMin: ckey=" + to_string(ck) +
                " real=" + to_string(rk) +
                (ck > rk ? " [C]" : ""),
                "deletemin", false, "delete");
        }

        snap.nextStep();
        snap.capture(sh1, "Heap vacio tras extraer todos los elementos.");
    }

    //  EJEMPLO 4: Tasa de corrupción acotada (ε = 0.1, T = 4)
    
    {
        Node::resetIds(); Item::resetIds();
        SoftHeap sh(0.1); // T = ceil(log2(10)) = 4
        SnapshotLogger snap(4, "Tasa de corrupcion acotada (epsilon=0.1, threshold=4)", log);

        snap.nextStep();
        snap.capture(sh, "Estado inicial (epsilon=0.1, T=4). "
                         "Solo rango > 4 corrompe.");

        int keys[] = {50, 23, 7, 42, 15, 31, 3, 28, 19, 36, 11, 44, 6, 25, 38, 9};
        for (int k : keys) {
            sh.insert(k, k);
            snap.nextStep();
            snap.capture(sh, "Insertar " + to_string(k), "insert", false, "insert");
        }

        snap.nextStep();
        snap.capture(sh, "16 elementos. Tasa de corrupcion debe ser <= 10%.");

        for (int i = 0; i < 8; i++) {
            sh.setObserver([&](const string& event) {
                if (event == "pre_sift") {
                    snap.nextStep();
                    snap.capture(sh, "Pre-sift: estructura antes de recolectar.",
                                 "sift", true, "sift");
                }
                else if (event == "post_sift") {
                    snap.nextStep();
                    snap.capture(sh, "Post-sift: items recolectados.",
                                 "sift", false, "sift");
                }
            });

            auto [ck, rk, rv, id] = sh.deleteMin();
            sh.clearObserver();

            snap.nextStep();
            snap.capture(sh,
                "deleteMin #" + to_string(i+1) + ": ckey=" + to_string(ck) +
                " real=" + to_string(rk) + (ck > rk ? " [C]" : ""),
                "deletemin", false, "delete");
        }

        snap.nextStep();
        snap.capture(sh, "Tras 8 extracciones. Estructura restante.");
    }

    //  EJEMPLO 5: Ordenamiento aproximado (ε = 0.2, T = 3)

    {
        Node::resetIds(); Item::resetIds();
        SoftHeap sh(0.2); // T = ceil(log2(5)) = 3
        SnapshotLogger snap(5, "Ordenamiento aproximado (epsilon=0.2, threshold=3)", log);

        snap.nextStep();
        snap.capture(sh, "Estado inicial");

        int keys[] = {30, 10, 50, 20, 40, 5, 35, 15, 45, 25};
        for (int k : keys) {
            sh.insert(k, k);
            snap.nextStep();
            snap.capture(sh, "Insertar " + to_string(k), "insert", false, "insert");
        }

        snap.nextStep();
        snap.capture(sh, "10 elementos listos. Extraccion aproximadamente ordenada:");

        string order = "Orden de extraccion (ckey->real): ";
        bool first = true;
        while (!sh.isEmpty()) {
            auto [ck, rk, rv, id] = sh.deleteMin();
            if (ck == -1) break;

            if (!first) order += ", ";
            order += to_string(ck) + "->" + to_string(rk);
            if (ck != rk) order += "*";
            first = false;

            snap.nextStep();
            snap.capture(sh,
                "deleteMin: ckey=" + to_string(ck) + " real=" + to_string(rk) +
                (ck > rk ? " [CORROMPIDO]" : " [limpio]"),
                "deletemin", false, "delete");
        }

        snap.nextStep();
        snap.capture(sh, order);
    }

    //  EJEMPLO 6: Minimalista paso a paso (ε = 0.5, T = 1)

    {
        Node::resetIds(); Item::resetIds();
        SoftHeap sh(0.5); // T = 1
        SnapshotLogger snap(6, "Ejemplo Minimalista (epsilon=0.5, threshold=1)", log);

        snap.nextStep();
        snap.capture(sh, "Estado inicial: Heap vacio. T=1");

        // Insertamos 4 elementos
        int keys[] = {10, 20, 5, 15};
        for (int k : keys) {
            // Recuerda que ahora insertamos (peso, vertice)
            sh.insert(k, k); 
            snap.nextStep();
            snap.capture(sh, "Tras insertar " + to_string(k), "insert");
        }

        // Hacemos una extracción para forzar el sift y ver el desmantelamiento
        auto [ck, rk, v, id] = sh.deleteMin();
        snap.nextStep();
        
        string desc = "deleteMin: extraido ckey=" + to_string(ck) + ", real=" + to_string(rk);
        if (ck > rk) desc += " [CORROMPIDO]";
        
        snap.capture(sh, desc, "deletemin");
    }

    //  EJEMPLO 7: Prim paso a paso con Grafo Pequeño (ε = 0.5)
    {
        Node::resetIds(); Item::resetIds();
        SoftHeap sh(0.5); // T=1
        SnapshotLogger snap(7, "Prim en Grafo Pequeno (epsilon=0.5)", log);
        
        // Grafo de 4 nodos:
        // 0 --(10)-- 1
        // | \        |
        //(5) \       |(1)
        // |   \      |
        // 2 --(2)--- 3
        struct SmallEdge { int to, weight; };
        vector<vector<SmallEdge>> adj(4);
        adj[0] = {{1, 10}, {2, 5}};
        adj[1] = {{0, 10}, {2, 2}, {3, 1}};
        adj[2] = {{0, 5}, {1, 2}, {3, 8}};
        adj[3] = {{1, 1}, {2, 8}};

        vector<bool> visited(4, false);

        snap.nextStep();
        snap.capture(sh, "Prim: Iniciando en nodo origen 0. Insertamos (peso 0, nodo 0).");

        sh.insert(0, 0); 

        while(!sh.isEmpty()){
            auto [ck, rk, u, id] = sh.deleteMin();
            if(ck == -1) break;

            snap.nextStep();
            snap.capture(sh, "Prim: extrae nodo " + to_string(u) + " (peso de arista " + to_string(rk) + ")" + (ck > rk ? " [CORROMPIDO]" : ""), "deletemin");

            if(visited[u]) continue;
            visited[u] = true;

            for(auto edge : adj[u]){
                if(!visited[edge.to]){
                    sh.insert(edge.weight, edge.to); // PRIM: inserta solo el PESO
                    snap.nextStep();
                    snap.capture(sh, "Prim: insertando arista hacia nodo " + to_string(edge.to) + " (peso " + to_string(edge.weight) + ")", "insert");
                }
            }
        }
    }

    //  EJEMPLO 8: Dijkstra paso a paso con Grafo Pequeño (ε = 0.5)
    {
        Node::resetIds(); Item::resetIds();
        SoftHeap sh(0.5); // T=1
        SnapshotLogger snap(8, "Dijkstra en Grafo Pequeno (epsilon=0.5)", log);
        
        struct SmallEdge { int to, weight; };
        vector<vector<SmallEdge>> adj(4);
        adj[0] = {{1, 10}, {2, 5}};
        adj[1] = {{0, 10}, {2, 2}, {3, 1}};
        adj[2] = {{0, 5}, {1, 2}, {3, 8}};
        adj[3] = {{1, 1}, {2, 8}};

        vector<int> dist(4, 999999);

        snap.nextStep();
        snap.capture(sh, "Dijkstra: Iniciando en nodo origen 0. Insertamos (dist 0, nodo 0).");

        dist[0] = 0;
        sh.insert(0, 0);

        while(!sh.isEmpty()){
            auto [ck, rk, u, id] = sh.deleteMin();
            if(ck == -1) break;

            snap.nextStep();
            snap.capture(sh, "Dijkstra: extrae nodo " + to_string(u) + " (dist acumulada " + to_string(rk) + ")" + (ck > rk ? " [CORROMPIDO]" : ""), "deletemin");

            if(rk > dist[u]) continue;

            for(auto edge : adj[u]){
                if(dist[u] + edge.weight < dist[edge.to]){
                    dist[edge.to] = dist[u] + edge.weight;
                    sh.insert(dist[edge.to], edge.to); // DIJKSTRA: inserta la DISTANCIA TOTAL ACUMULADA
                    snap.nextStep();
                    snap.capture(sh, "Dijkstra: insertando camino hacia nodo " + to_string(edge.to) + " (distancia total " + to_string(dist[edge.to]) + ")", "insert");
                }
            }
        }
    }

    // ===================== Salida NDJSON =====================
    for (const auto& line : log) {
        cout << line << "\n";
    }

    return 0;
}
