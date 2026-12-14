#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <vector>

#include "ShaderProgram.h"

// Data structure for storing a triangular mesh
class TriMesh
{
public:
    int NumVertices; // number of vertices in a mesh
    int NumTris; // number of triangles in a mesh

    // buffers for graphics rendering 
    GLuint vao;
    GLuint vbo;
    GLuint ebo; // element buffer object for vertex indices

    std::vector<glm::vec4> vertices; // vertex positions
    std::vector<glm::vec3> vertColors; //vertex colors
    std::vector<glm::vec3> vertNormals; // vertex normals
    std::vector<glm::vec2> texCoords;
    int useSingleColor; // If TRUE, a single color is used
    glm::vec3 segColor; // Used when useSingleColor is TRUE.
    glm::mat4 modelTransform = glm::mat4(1.0f); // instance(model) transformation matrix

    std::vector<unsigned int> indices; // 3 * numTris indices
    std::vector<glm::vec3> faceNormals; // numTri normals

    // Auxiliary variables for bounding volume
    glm::vec3 bboxMin; // the lower left corner of the bounding box 
    glm::vec3 bboxMax; // the upper right corner of the bounding box
    glm::vec3 objCenter; // center point of the object
    
    TriMesh() : NumVertices(0), NumTris(0) {}
    ~TriMesh() {
        // Free GPU buffers 
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ebo);
        glDeleteVertexArrays(1, &vao);
    }

    void initGL();

    void render(ShaderProgram *pShader);

    const std::vector<glm::vec3> &getNormals() const { return vertNormals; }

    // Create an axis-aligned bounding box of the object
    void buildBoundingBox();

    // Set the model transformation matrix of the object so that
    // the centroid of the object becomes  the origin and the
    // size of object becomes the order of magnitude of 1 
    // after transformation
    void scaleObjectWithBBox(bool verbose = false);
};

// Data structure for storing Bezier curve
class PolyLine 
{
public:
    int NumVertices;

    // buffers for graphics rendering 
    GLuint vao;
    GLuint vbo;

    std::vector<glm::vec4> vertices;

    glm::vec3 color;
    glm::mat4 modelTransform;

    PolyLine() : NumVertices(0) {}
    PolyLine(const std::vector<glm::vec4> &pts) {
        vertices.insert(vertices.begin(), pts.begin(), pts.end());
        NumVertices = vertices.size();
    }

    ~PolyLine() {
        // Free GPU buffers 
        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
    }

    void initGL();
    void render(ShaderProgram *pShader);
};

class SurfaceOfRev : public TriMesh
{
public:
    PolyLine profileCrv;
    SurfaceOfRev() {}
    SurfaceOfRev(const std::vector<glm::vec4> &pts, int nR);
};

