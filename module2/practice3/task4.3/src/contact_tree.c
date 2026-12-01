#include "contact_tree.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int compare_nodes(const Contact *left, const Contact *right)
{
    int result = contact_compare(left, right);

    if (result != 0) {
        return result;
    }
    if (left->sequence < right->sequence) {
        return -1;
    }
    if (left->sequence > right->sequence) {
        return 1;
    }
    return 0;
}

static int contains_pointer(const Contact *root, const Contact *contact)
{
    if (root == NULL) {
        return 0;
    }
    if (root == contact) {
        return 1;
    }
    return contains_pointer(root->left, contact) ||
           contains_pointer(root->right, contact);
}

static Contact *build_balanced(Contact **nodes, size_t start, size_t end)
{
    size_t middle;
    Contact *root;

    if (start >= end) {
        return NULL;
    }

    middle = start + (end - start) / 2;
    root = nodes[middle];
    root->left = build_balanced(nodes, start, middle);
    root->right = build_balanced(nodes, middle + 1, end);
    return root;
}

static int collect_in_order(Contact *root, Contact **nodes, size_t capacity,
                            size_t *count)
{
    Contact **stack;
    size_t stack_size = 0;
    Contact *current = root;

    if (capacity == 0) {
        return root == NULL;
    }
    if (capacity > SIZE_MAX / sizeof(*stack)) {
        return 0;
    }

    stack = malloc(capacity * sizeof(*stack));
    if (stack == NULL) {
        return 0;
    }

    while (current != NULL || stack_size > 0) {
        while (current != NULL) {
            if (stack_size >= capacity) {
                free(stack);
                return 0;
            }
            stack[stack_size++] = current;
            current = current->left;
        }

        current = stack[--stack_size];
        if (*count >= capacity) {
            free(stack);
            return 0;
        }
        nodes[(*count)++] = current;
        current = current->right;
    }

    free(stack);
    return 1;
}

static Contact *detach_min(Contact *root, Contact **minimum)
{
    if (root->left == NULL) {
        *minimum = root;
        return root->right;
    }

    root->left = detach_min(root->left, minimum);
    return root;
}

static Contact *remove_node(Contact *root, const Contact *target,
                            Contact **removed)
{
    int comparison;
    Contact *successor;
    Contact *new_right;

    if (root == NULL) {
        return NULL;
    }

    comparison = compare_nodes(target, root);
    if (comparison < 0) {
        root->left = remove_node(root->left, target, removed);
        return root;
    }
    if (comparison > 0) {
        root->right = remove_node(root->right, target, removed);
        return root;
    }

    *removed = root;
    if (root->left == NULL) {
        return root->right;
    }
    if (root->right == NULL) {
        return root->left;
    }

    new_right = detach_min(root->right, &successor);
    successor->left = root->left;
    successor->right = new_right;
    return successor;
}

static void record_operation(ContactTree *tree)
{
    ++tree->operations_since_balance;
    if (tree->operations_since_balance >= CONTACT_TREE_REBALANCE_INTERVAL) {
        (void)contact_tree_rebalance(tree);
    }
}

static Contact *get_by_number_recursive(Contact *root, size_t number,
                                        size_t *current_number)
{
    Contact *found;

    if (root == NULL) {
        return NULL;
    }

    found = get_by_number_recursive(root->left, number, current_number);
    if (found != NULL) {
        return found;
    }

    ++(*current_number);
    if (*current_number == number) {
        return root;
    }

    return get_by_number_recursive(root->right, number, current_number);
}

typedef struct {
    const Contact *previous;
    size_t count;
    size_t max_depth;
} ValidationState;

static int validate_in_order(const Contact *root, ValidationState *state,
                             size_t depth, size_t expected_size)
{
    if (root == NULL) {
        return 1;
    }
    if (depth > expected_size + 1 || state->count >= expected_size) {
        return 0;
    }
    if (!validate_in_order(root->left, state, depth + 1, expected_size)) {
        return 0;
    }
    if (state->previous != NULL &&
        compare_nodes(state->previous, root) >= 0) {
        return 0;
    }
    state->previous = root;
    ++state->count;
    if (depth > state->max_depth) {
        state->max_depth = depth;
    }
    return validate_in_order(root->right, state, depth + 1, expected_size);
}

static size_t node_height(const Contact *root)
{
    size_t left_height;
    size_t right_height;

    if (root == NULL) {
        return 0;
    }
    left_height = node_height(root->left);
    right_height = node_height(root->right);
    return 1 + (left_height > right_height ? left_height : right_height);
}

void contact_tree_init(ContactTree *tree)
{
    if (tree == NULL) {
        return;
    }

    tree->root = NULL;
    tree->size = 0;
    tree->operations_since_balance = 0;
    tree->rebalance_count = 0;
    tree->next_sequence = 0;
}

int contact_compare(const Contact *left, const Contact *right)
{
    int result;

    if (left == NULL || right == NULL) {
        return 0;
    }

    result = strcoll(left->surname, right->surname);
    if (result != 0) {
        return result;
    }

    result = strcoll(left->first_name, right->first_name);
    if (result != 0) {
        return result;
    }

    return strcoll(left->patronymic, right->patronymic);
}

int contact_tree_insert(ContactTree *tree, Contact *contact)
{
    Contact **link;

    if (tree == NULL || contact == NULL || contact->left != NULL ||
        contact->right != NULL || contains_pointer(tree->root, contact)) {
        return 0;
    }

    if (contact->sequence == 0) {
        if (tree->next_sequence == UINT64_MAX) {
            return 0;
        }
        contact->sequence = ++tree->next_sequence;
    } else if (contact->sequence > tree->next_sequence) {
        tree->next_sequence = contact->sequence;
    }

    link = &tree->root;
    while (*link != NULL) {
        if (compare_nodes(contact, *link) < 0) {
            link = &(*link)->left;
        } else {
            link = &(*link)->right;
        }
    }

    *link = contact;
    ++tree->size;
    record_operation(tree);
    return 1;
}

int contact_tree_remove(ContactTree *tree, Contact *contact)
{
    Contact *removed = NULL;

    if (tree == NULL || contact == NULL ||
        !contains_pointer(tree->root, contact)) {
        return 0;
    }

    tree->root = remove_node(tree->root, contact, &removed);
    if (removed == NULL) {
        return 0;
    }

    removed->left = NULL;
    removed->right = NULL;
    --tree->size;
    record_operation(tree);
    return 1;
}

Contact *contact_tree_get_by_number(const ContactTree *tree, size_t number)
{
    size_t current_number = 0;

    if (tree == NULL || number == 0 || number > tree->size) {
        return NULL;
    }
    return get_by_number_recursive(tree->root, number, &current_number);
}

int contact_tree_rebalance(ContactTree *tree)
{
    Contact **nodes;
    size_t count = 0;

    if (tree == NULL) {
        return 0;
    }
    if (tree->size == 0) {
        tree->operations_since_balance = 0;
        ++tree->rebalance_count;
        return 1;
    }
    if (tree->size > SIZE_MAX / sizeof(*nodes)) {
        return 0;
    }

    nodes = malloc(tree->size * sizeof(*nodes));
    if (nodes == NULL) {
        return 0;
    }
    if (!collect_in_order(tree->root, nodes, tree->size, &count) ||
        count != tree->size) {
        free(nodes);
        return 0;
    }

    tree->root = build_balanced(nodes, 0, count);
    free(nodes);
    tree->operations_since_balance = 0;
    ++tree->rebalance_count;
    return 1;
}

static void destroy_subtree(Contact *root)
{
    if (root == NULL) {
        return;
    }
    destroy_subtree(root->left);
    destroy_subtree(root->right);
    free(root);
}

void contact_tree_destroy(ContactTree *tree)
{
    if (tree == NULL) {
        return;
    }
    destroy_subtree(tree->root);
    contact_tree_init(tree);
}

int contact_tree_is_valid(const ContactTree *tree)
{
    ValidationState state = {NULL, 0, 0};

    if (tree == NULL) {
        return 0;
    }
    if ((tree->root == NULL) != (tree->size == 0)) {
        return 0;
    }
    if (!validate_in_order(tree->root, &state, 1, tree->size)) {
        return 0;
    }
    return state.count == tree->size;
}

size_t contact_tree_height(const ContactTree *tree)
{
    return tree == NULL ? 0 : node_height(tree->root);
}

int parse_size_value(const char *text, size_t min_value, size_t max_value,
                     size_t *result)
{
    char *end = NULL;
    unsigned long value;

    if (text == NULL || result == NULL || text[0] == '\0' || text[0] == '-') {
        return 0;
    }

    errno = 0;
    value = strtoul(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        value < min_value || value > max_value) {
        return 0;
    }

    *result = (size_t)value;
    return 1;
}
