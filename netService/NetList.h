#ifndef _NETLIST_H
#define _NETLIST_H

struct list_head {
    struct list_head *next, *prev;
};

#define LIST_HEAD_INIT(name) { &(name), &(name) }

#define LIST_HEAD(name) \
	struct list_head name = LIST_HEAD_INIT(name)


static inline void INIT_LIST_HEAD(struct list_head *list)
{
    list->next = list;
    list->prev = list;
}

static inline void __list_add(struct list_head *pNew,
    struct list_head *prev,
    struct list_head *next)
{
    next->prev = pNew;
    pNew->next = next;
    pNew->prev = prev;
    prev->next = pNew;
}

static inline void list_add(struct list_head *pNew, struct list_head *head)
{
    __list_add(pNew, head, head->next);
}


static inline void list_add_tail(struct list_head *pNew, struct list_head *head)
{
    __list_add(pNew, head->prev, head);
}

static inline void __list_del(struct list_head * prev, struct list_head * next)
{
    next->prev = prev;
    prev->next = next;
}


static inline void list_del(struct list_head *entry)
{
    __list_del(entry->prev, entry->next);

}

// Delete Entry node from List
static inline void __list_del_entry(struct list_head *entry)
{
    __list_del(entry->prev, entry->next);
}

//Delete Entry node from Double list and Entry node pre and next  point to itself
static inline void list_del_init(struct list_head *entry)
{
    __list_del_entry(entry);
    INIT_LIST_HEAD(entry);
}


// New node replace Old node
static inline void list_replace(struct list_head *old,
    struct list_head *pNew)
{
    pNew->next = old->next;
    pNew->next->prev = pNew;
    pNew->prev = old->prev;
    pNew->prev->next = pNew;
}

// Whether link list is a empty
static inline int list_empty(const struct list_head *head)
{
    return head->next == head;
}


#define list_first_entry(ptr, type, member) \
	list_entry((ptr)->next, type, member)

#ifndef __WIN__
//#define offsetof(TYPE, MEMBER) ((size_t) &((TYPE *)0)->MEMBER)
#endif 

#define container_of(obj, type, memb) \
	((type *)(((char *)obj) - offsetof(type, memb)))

#define list_entry(ptr, type, member) \
	container_of(ptr, type, member)


#define list_for_each(pos, head) \
    for (pos = (head)->next; pos != (head); pos = pos->next)

#define list_for_each_safe(pos, n, head) \
	for (pos = (head)->next, n = pos->next; pos != (head); \
		pos = n, n = pos->next)

#define list_for_each_entry(pos, head, member)				\
	for (pos = list_entry((head)->next, typeof(*pos), member);	\
	     &pos->member != (head); 	\
	     pos = list_entry(pos->member.next, typeof(*pos), member))
#endif //!@_NETLIST_H
