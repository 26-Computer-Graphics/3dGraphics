#include "Geometry.h"

#define BUFFER_OFFSET(x)  ((const void*) (x))

#include <iostream>

void TriMesh::initGL()
{
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // buffer layout: [positions | colors | normals | texCoords] (only the ones present)
    size_t N = vertices.size();
    size_t posSize = sizeof(glm::vec4) * N;
    size_t colSize = (vertColors.size() == N) ? sizeof(glm::vec3) * N : 0;
    size_t norSize = (vertNormals.size() == N) ? sizeof(glm::vec3) * N : 0;
    size_t texSize = (texCoords.size() == N) ? sizeof(glm::vec2) * N : 0;

    glBufferData(GL_ARRAY_BUFFER, posSize + colSize + norSize + texSize, NULL, GL_STATIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, posSize, vertices.data());
    if (colSize) glBufferSubData(GL_ARRAY_BUFFER, posSize, colSize, vertColors.data());
    if (norSize) glBufferSubData(GL_ARRAY_BUFFER, posSize + colSize, norSize, vertNormals.data());
    if (texSize) glBufferSubData(GL_ARRAY_BUFFER, posSize + colSize + norSize, texSize, texCoords.data());

    useSingleColor = colSize ? 0 : 1;

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(unsigned int) * indices.size(),
        indices.data(), GL_STATIC_DRAW);
}

void TriMesh::render(ShaderProgram* pShader) {
    // set model (instance) transformation
    pShader->setModelMat(modelTransform);

    // bind the model's VAO
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // set the vertex attributes
    GLuint vPos = glGetAttribLocation(pShader->program, "vPosition");
    glEnableVertexAttribArray(vPos);
    glVertexAttribPointer(vPos, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(0));

    // set a flag for constant color        
    if (useSingleColor) {
        pShader->setIsSingleColor(1);
        pShader->setSegColor(segColor);
    }
    else {
        pShader->setIsSingleColor(0);
        // get colors from vertex attribute
        if (!vertColors.empty()) {
            GLuint vCol = glGetAttribLocation(pShader->program, "vColor");
            glEnableVertexAttribArray(vCol);
            glVertexAttribPointer(vCol, 3, GL_FLOAT, GL_FALSE, 0,
                BUFFER_OFFSET(sizeof(glm::vec4) * vertices.size()));
        }
    }

    size_t N = vertices.size();
    size_t offset = sizeof(glm::vec4) * N;
    if (vertColors.size() == N) offset += sizeof(glm::vec3) * N;

    // vertex normals (skipped if the shader has no vNormal)
    if (vertNormals.size() == N) {
        GLint vNor = glGetAttribLocation(pShader->program, "vNormal");
        if (vNor >= 0) {
            glEnableVertexAttribArray(vNor);
            glVertexAttribPointer(vNor, 3, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(offset));
        }
        offset += sizeof(glm::vec3) * N;
    }

    // texture coordinates (skipped if the shader has no vTexCoord)
    if (texCoords.size() == N) {
        GLint vTex = glGetAttribLocation(pShader->program, "vTexCoord");
        if (vTex >= 0) {
            glEnableVertexAttribArray(vTex);
            glVertexAttribPointer(vTex, 2, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(offset));
        }
    }

    glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

// Create an axis-aligned bounding box of the object
void TriMesh::buildBoundingBox() {
    if (vertices.empty())
        return;

    bboxMin = glm::vec3(FLT_MAX, FLT_MAX, FLT_MAX);
    bboxMax = glm::vec3(-FLT_MAX, -FLT_MAX, -FLT_MAX);

    for (size_t i = 0; i < vertices.size(); i++) {
        for (int k = 0; k < 3; k++) {
            if (vertices[i][k] < bboxMin[k])
                bboxMin[k] = vertices[i][k];
            if (vertices[i][k] > bboxMax[k])
                bboxMax[k] = vertices[i][k];
        }
    }
    objCenter = (bboxMin + bboxMax) * 0.5f;
}

// Set the model transformation matrix of the object so that
// the centroid of the object becomes  the origin and the
// size of object becomes the order of magnitude of 1 
// after transformation
void TriMesh::scaleObjectWithBBox(bool verbose) {
    buildBoundingBox();

    // Find the longest side of the bounding box 
    glm::vec3 objScale = bboxMax - bboxMin;

    float maxScale = objScale[0];
    maxScale = (objScale[1] > maxScale) ? objScale[1] : maxScale;
    maxScale = (objScale[2] > maxScale) ? objScale[2] : maxScale;

    if (verbose) {
        std::cout << "Size of the bounding box = (" <<
            objScale[0] << "," << objScale[1] << "," << objScale[2] << ")\n";
        std::cout << "Scale applied = " << (1 / maxScale) << "\n";
        std::cout << "Object center = (" <<
            objCenter[0] << "," << objCenter[1] << "," << objCenter[2] << ")\n";
    }

    // Scale the object by 1/maxScale
    modelTransform = glm::mat4(1.0f);
    modelTransform = glm::scale(modelTransform, glm::vec3(1.0f / maxScale));
    modelTransform = glm::translate(modelTransform, -objCenter);
}

void PolyLine::initGL() {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(glm::vec4) * vertices.size(),
        vertices.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
}

void PolyLine::render(ShaderProgram* pShader) {
    //set a constant color
    pShader->setIsSingleColor(1);
    pShader->setSegColor(color);
    pShader->setModelMat(modelTransform);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    GLuint vPos = glGetAttribLocation(pShader->program, "vPosition");
    glEnableVertexAttribArray(vPos);
    glVertexAttribPointer(vPos, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(0));

    glDrawArrays(GL_LINE_STRIP, 0, NumVertices);
    glBindVertexArray(0);
}

SurfaceOfRev::SurfaceOfRev(const std::vector<glm::vec4>& pts, int nR)
{
    profileCrv = PolyLine(pts);

    GLfloat deltaR = 2.0 * glm::pi<float>() / (GLfloat)nR;
    int nV = profileCrv.NumVertices - 1;

    NumVertices = (nV + 1) * (nR + 1);
    NumTris = nR * nV * 2;

    vertices.resize(NumVertices);
    indices.resize(NumTris * 3);

    for (int j = 0; j <= nV; j++) {
        for (int i = 0; i <= nR; i++) {
            glm::vec3 crvPt = profileCrv.vertices[j];
            glm::vec3 pt;

            pt.x = crvPt.x * cos(deltaR * (GLfloat)i);
            pt.y = crvPt.x * sin(deltaR * (GLfloat)i);
            pt.z = crvPt.z; ////deltaV * (GLfloat)j;
            vertices[(nR + 1) * j + i] = glm::vec4(pt, 1.0);
        }
    }

    for (int j = 0; j < nV; j++) {
        for (int i = 0; i < nR; i++) {
            int quadId = nR * j + i;
            indices[6 * quadId] = (nR + 1) * j + i;
            indices[6 * quadId + 1] = (nR + 1) * j + i + 1;
            indices[6 * quadId + 2] = (nR + 1) * (j + 1) + i;
            indices[6 * quadId + 3] = (nR + 1) * (j + 1) + i;
            indices[6 * quadId + 4] = (nR + 1) * j + i + 1;
            indices[6 * quadId + 5] = (nR + 1) * (j + 1) + i + 1;
        }
    }
}