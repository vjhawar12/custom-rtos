#ifndef NODE_H
#define NODE_H

// intrusive doubly linked list nodes -- no nullptr nodes allowed!
class node_t {
private:
    node_t* next = nullptr;
    node_t* prev = nullptr;
    tcb_t* owner = nullptr;

public:
    node_t() {
        this->next = this;
        this->prev = this;
        this->owner = nullptr;
    }

    node_t(node_t* next, node_t* prev, tcb_t* owner) {
        if (next == nullptr || prev == nullptr || owner == nullptr) {
            this->next = this;
            this->prev = this;
        } else {
            this->next = next;
            this->prev = prev;
            this->owner = owner;
        }
    }


    bool circular() {
        return this->next == this || this->prev == this;
    }

    const node_t* get_next() const {
        return next;
    }

    const node_t* get_prev() const {
        return prev;
    }

    const tcb_t* get_owner() const {
        return owner;
    }

    node_t* unlink() {
        this->prev->next = this->next;
        this->next->prev = this->prev;
        this->next = nullptr;
        this->prev = nullptr;
        return this;
    }

    node_t* link(node_t* insert_after) {
        node_t* next = insert_after->next;
        insert_after->next = this;
        this->next = next;
        this->prev = insert_after;
        next->prev = this;
        return this;
    }
};

#endif
