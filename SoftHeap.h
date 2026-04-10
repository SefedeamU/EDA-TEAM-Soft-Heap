

#ifndef SOFT_HEAP_H
#define SOFT_HEAP_H

#include <list>
#include <cmath>
#include <algorithm>
#include <tuple>
#include <utility>
#include <functional>
#include <string>

struct Item {
    int key;    // clave original (verdadera, nunca cambia)
    int vertex; // opcional: para aplicaciones como MST
    int id;     // identificador único

    Item(int k, int v) : key(k), vertex(v), id(nextId()) {}

    static void resetIds() { idCounter() = 1; }

private:
    static int& idCounter() { static int c = 1; return c; }
    static int nextId() { return idCounter()++; }
};



struct Node {
    int id;
    int ckey;
    int rank;
    Node* left;
    Node* right;
    std::list<Item> items;

    // Nodo hoja: contiene un solo item con la clave dada
    Node(int key, int vertex)
        : id(nextId()), ckey(key), rank(0),
          left(nullptr), right(nullptr) {
        items.emplace_back(key, vertex);
    }

    // Nodo interno: resultado de link, inicialmente sin items
    Node(int r, Node* l, Node* ri)
        : id(nextId()), ckey(0), rank(r),
          left(l), right(ri) {}

    bool isLeaf() const { return !left && !right; }

    static void resetIds() { idCounter() = 1; }

private:
    static int& idCounter() { static int c = 1; return c; }
    static int nextId() { return idCounter()++; }
};



struct HeadNode {
    Node* tree;
    HeadNode* next;
    HeadNode* prev;
    HeadNode* sufmin;
    int rank;

    HeadNode(Node* t)
        : tree(t), next(nullptr), prev(nullptr),
          sufmin(this), rank(t ? t->rank : 0) {}
};


// ========================= SoftHeap =========================

class SoftHeap {
public:
    // Callback opcional para observar eventos internos.
    // El string describe el evento; el SoftHeap& permite inspeccionar el estado.
    using Observer = std::function<void(const std::string& event)>;

private:
    double epsilon_;
    int threshold_;     // T = ⌈log₂(1/ε)⌉
    HeadNode* head_;
    HeadNode* tail_;
    int size_;
    Observer observer_;

    void notify(const std::string& event) {
        if (observer_) observer_(event);
    }

   
    void sift(Node* v) {
        if (!v->left && !v->right) return;

        // Asegurar que el hijo izquierdo existe
        if (!v->left) std::swap(v->left, v->right);
        if (!v->left) return;

        // --- Ronda 1 ---
        // Elegir hijo con menor ckey como izquierdo
        if (v->right && v->right->ckey < v->left->ckey) {
            std::swap(v->left, v->right);
        }

        notify("pre_sift_round1");

        // Tomar TODOS los items del hijo izquierdo
        v->ckey = v->left->ckey;
        v->items.splice(v->items.end(), v->left->items);

        // Manejar hijo izquierdo agotado
        if (v->left->isLeaf()) {
            delete v->left;
            v->left = v->right;
            v->right = nullptr;
        } else {
            sift(v->left);  // reponer recursivamente
        }

        notify("post_sift_round1");

        // --- Ronda 2 (SOLO si rank > threshold) ---
        if (v->rank > threshold_ && v->left) {
            if (v->right && v->right->ckey < v->left->ckey) {
                std::swap(v->left, v->right);
            }

            notify("pre_sift_round2");

            // ckey puede INCREMENTAR → items de ronda 1 se corrompen
            v->ckey = v->left->ckey;
            v->items.splice(v->items.end(), v->left->items);

            if (v->left->isLeaf()) {
                delete v->left;
                v->left = v->right;
                v->right = nullptr;
            } else {
                sift(v->left);
            }

            notify("post_sift_round2");
        }
    }

    Node* link(Node* x, Node* y) {
        Node* z = new Node(x->rank + 1, x, y);
        notify("post_link_pre_sift");
        sift(z);
        return z;
    }

    void updateSufmin() {
        if (!head_) return;

        HeadNode* t = head_;
        while (t->next) t = t->next;
        tail_ = t;

        t->sufmin = t;
        HeadNode* h = t->prev;
        while (h) {
            if (h->tree->ckey <= h->next->sufmin->tree->ckey)
                h->sufmin = h;
            else
                h->sufmin = h->next->sufmin;
            h = h->prev;
        }
    }

    void repeatedCombine(HeadNode* h) {
        while (h->next && h->rank == h->next->rank) {
            HeadNode* h2 = h->next;

            notify("pre_combine");

            Node* newTree = link(h->tree, h2->tree);

            HeadNode* newHead = new HeadNode(newTree);
            newHead->rank = newTree->rank;
            newHead->prev = h->prev;
            newHead->next = h2->next;

            if (h->prev) h->prev->next = newHead;
            else head_ = newHead;
            if (h2->next) h2->next->prev = newHead;

            delete h;
            delete h2;
            h = newHead;

            notify("post_combine");
        }
        updateSufmin();
    }

    void removeHead(HeadNode* h) {
        if (h->prev) h->prev->next = h->next;
        else head_ = h->next;
        if (h->next) h->next->prev = h->prev;
        else tail_ = h->prev;
        delete h;
        updateSufmin();
    }

    void destroyTree(Node* n) {
        if (!n) return;
        destroyTree(n->left);
        destroyTree(n->right);
        delete n;
    }

public:
    SoftHeap(double epsilon)
        : epsilon_(epsilon), head_(nullptr), tail_(nullptr),
          size_(0), observer_(nullptr) {
        threshold_ = static_cast<int>(std::ceil(std::log2(1.0 / epsilon)));
    }

    ~SoftHeap() {
        HeadNode* h = head_;
        while (h) {
            HeadNode* next = h->next;
            destroyTree(h->tree);
            delete h;
            h = next;
        }
    }

    SoftHeap(const SoftHeap&) = delete;
    SoftHeap& operator=(const SoftHeap&) = delete;

    double          getEpsilon()   const { return epsilon_; }
    int             getThreshold() const { return threshold_; }
    int             getSize()      const { return size_; }
    bool            isEmpty()      const { return head_ == nullptr; }
    const HeadNode* getHead()      const { return head_; }

    void setObserver(Observer obs) { observer_ = std::move(obs); }
    void clearObserver() { observer_ = nullptr; }
    void insert(int key, int vertex) {
        Node* leaf = new Node(key, vertex);

        HeadNode* newHead = new HeadNode(leaf);
        newHead->rank = 0;

        newHead->next = head_;
        newHead->prev = nullptr;
        if (head_) head_->prev = newHead;
        head_ = newHead;
        if (!tail_) tail_ = newHead;

        size_++;

        notify("post_insert_pre_combine");

        repeatedCombine(head_);
    }

    std::pair<int,int> findMin() const {
        if (!head_) return {-1, -1};
        HeadNode* minH = head_->sufmin;
        if (minH->tree->items.empty()) return {-1, -1};
        const Item& it = minH->tree->items.front();
        return {minH->tree->ckey, it.key};
    }

    std::tuple<int,int,int,int> deleteMin() {
        if (!head_) return {-1, -1, -1, -1};

        HeadNode* minH = head_->sufmin;
        Node* root = minH->tree;
        if (root->items.empty()) return {-1, -1, -1, -1};

        // Guardar ckey ANTES de cualquier modificación
        int reportedCkey = root->ckey;

        Item extracted = root->items.front();
        root->items.pop_front();
        size_--;

        if (root->items.empty()) {
            if (root->isLeaf()) {
                notify("pre_dismantle");
                destroyTree(root);
                removeHead(minH);
                notify("post_dismantle");
            } else {
                notify("pre_sift");
                sift(root);
                updateSufmin();
                notify("post_sift");
            }
        } else {
            updateSufmin();
        }

        return {reportedCkey, extracted.key, extracted.vertex, extracted.id};
    }

    void meld(SoftHeap& other) {
        if (!other.head_) return;
        if (!head_) {
            head_ = other.head_;
            tail_ = other.tail_;
            size_ = other.size_;
            other.head_ = other.tail_ = nullptr;
            other.size_ = 0;
            updateSufmin();
            return;
        }

        // Intercalar las dos listas por rango
        HeadNode* h1 = head_;
        HeadNode* h2 = other.head_;
        HeadNode* newHead = nullptr;
        HeadNode* newTail = nullptr;

        auto append = [&](HeadNode* h) {
            h->prev = newTail;
            h->next = nullptr;
            if (newTail) newTail->next = h;
            else newHead = h;
            newTail = h;
        };

        while (h1 && h2) {
            if (h1->rank <= h2->rank) {
                HeadNode* nxt = h1->next; append(h1); h1 = nxt;
            } else {
                HeadNode* nxt = h2->next; append(h2); h2 = nxt;
            }
        }
        while (h1) { HeadNode* nxt = h1->next; append(h1); h1 = nxt; }
        while (h2) { HeadNode* nxt = h2->next; append(h2); h2 = nxt; }

        head_ = newHead;
        tail_ = newTail;
        size_ += other.size_;
        other.head_ = other.tail_ = nullptr;
        other.size_ = 0;

        notify("post_meld_pre_combine");

        // Combinar árboles del mismo rango
        HeadNode* h = head_;
        while (h) {
            if (h->next && h->rank == h->next->rank) {
                repeatedCombine(h);
                h = head_;
            } else {
                h = h->next;
            }
        }
        updateSufmin();
    }
};

#endif
