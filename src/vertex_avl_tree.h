//
// Created by rkindela on 31-03-19.
//

#ifndef PMTOOL_VERTEX_AVL_TREE_H
#define PMTOOL_VERTEX_AVL_TREE_H

#include "avl.h"
#include "HalfEdge.h"

// Groups all the Vertex copies that have the same coordinates. The siblings link the nodes in
// sorted order, so the neighbors are reached without walking the tree.
struct VertexAvlTreeNode: public Comparable<VertexAvlTreeNode*>
{
    vector<Vertex*> sameVertexlist;
    VertexAvlTreeNode* leftSibling;
    VertexAvlTreeNode* rightSibling;

    VertexAvlTreeNode();
    VertexAvlTreeNode(Vertex* vertex);
    VertexAvlTreeNode(const vector<Vertex*>& vertex);
    ~VertexAvlTreeNode();
    bool operator==(const VertexAvlTreeNode& vertexAvlTreeNode);
    bool operator<(const VertexAvlTreeNode& vertexAvlTreeNode);

    cmp_t Compare(VertexAvlTreeNode* key) const {
        return (*key == *this) ? EQ_CMP
                               : ((*key < *this) ? MIN_CMP : MAX_CMP);
    }

    void merge(const VertexAvlTreeNode& vertexAvlTreeNode);
    void try_2_add(Vertex* vertex);
};

typedef AvlNode<VertexAvlTreeNode*> VTnode;

/**
 * Speeds up finding the face that contains a point. Vertices are kept in a balanced tree sorted by
 * x and then y, so the neighbors of a new point in that order are cheap to find and are likely to
 * touch the face that contains it.
 *
 * It is a heuristic: it can miss, and then Triangulation checks every face.
 * NOTE: flips do not update every Vertex::edge, so some candidates are outdated. The result is
 * still correct, because each face is tested before it is returned, but misses are more frequent.
 */
class VertexLocator
{
private:
    AvlTree<VertexAvlTreeNode*>* vertexTree;
    static VertexLocator* vtxlocator;
    VertexLocator();

public:
    static VertexLocator* instance();
    ~VertexLocator();
    void buildTreeFromVertexes(const vector<Vertex*>& vertexes);
    VertexAvlTreeNode* add(Vertex* vertex);
    Face* getFaceWithPointInside(Vertex* vertex, int& inside);
    void reset();
    void cleanTree(VTnode *p) {
        if (!p) return;
        delete p->Data();
        cleanTree(p->Subtree(AvlNode<VertexAvlTreeNode*>::LEFT));
        cleanTree(p->Subtree(AvlNode<VertexAvlTreeNode*>::RIGHT));
    }
    void remove(VTnode * node);
};


#endif //PMTOOL_VERTEX_AVL_TREE_H
