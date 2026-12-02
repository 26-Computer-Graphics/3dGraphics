#pragma once

#include <glm/glm.hpp>
#include <array>
#include <vector>

class Book {
public:
    enum class PageImage { None, SmallBook, BigBook };

    glm::vec3 position;
    glm::vec3 rotation;
    glm::vec3 dimensions;
    glm::vec2 coverScale{0.92f, 1.0f};
    float spineHeight = 0.30f;
    float spineTilt = 0.0f;
    glm::vec3 color;
    glm::vec3 paperEdgeColor{0.74f, 0.58f, 0.28f};
    bool opensFromRight = false;
    bool equalPageThickness = false;
    bool fixedSpine = false;
    float lowerPageShare = 17.0f / 26.0f;
    float bookmarkScale = 1.0f;
    float bookmarkThicknessScale = 1.0f;
    PageImage pageImage = PageImage::None;

    explicit Book(const glm::vec3 &position = glm::vec3(0.0f),
                  const glm::vec3 &dimensions = glm::vec3(0.50f, 0.04f, 0.675f),
                  bool withBookmark = true);

    static bool initialize();
    static void shutdown();
    void toggle() { setOpen(!open); }
    void setOpen(bool value, bool animate = true);
    void useFixedPagePoses(float maximumAngle = 90.0f, float sag = 0.0f);
    void update(float deltaTime);
    bool handleClick(const glm::vec3 &rayStart, const glm::vec3 &rayEnd);
    bool hit(const glm::vec3 &rayStart, const glm::vec3 &rayEnd,
             float *distance = nullptr) const;
    void draw(const glm::mat4 &viewProjection, const glm::vec3 &cameraPosition) const;

private:
    struct PagePose {
        float angle = 0.0f;
        std::array<std::vector<glm::vec2>, 2> offsets;
    };
    std::array<PagePose, 2> pagePoses;
    float maximumOpeningAngle = 180.0f;
    float upperPageSag = 0.0f;
    std::array<glm::mat4, 5> bakedRestFrames{};
    std::array<float, 2> bakedLayerGaps{};
    float bakedBindingRing = 20.0f;
    float bakedBookmarkScale = 1.0f;
    float bakedBookmarkThicknessScale = 1.0f;
    bool bakedFixedSpine = false;
    bool open = false;
    float openingAngle = 0.0f;
    bool closingContact = false;
    float requestedClosingAngle = 0.0f;
    bool bookmarkEnabled;
    mutable std::array<std::vector<glm::vec3>, 2> pageNodes;
    mutable std::array<std::vector<float>, 2> pageMeshes;
    mutable std::array<glm::mat4, 5> pageFrames{};
    mutable glm::mat4 bookmarkFrame{1.0f};
    mutable float bookmarkClearance = 0.0f;
    mutable int remainingRelaxations = 0;
    float minimumClosingAngle() const;
    bool pagePosesMatch() const;
    bool loadFixedPagePoses(float maximumAngle);
    void prepareFixedPagePoses();
    std::array<std::vector<glm::vec2>, 2> samplePagePose(float angle) const;
    void refreshBakedPages() const;
    void refreshPages(int iterations) const;
    std::array<glm::mat4, 5> parts(float &spineLength, float angle) const;
    glm::mat4 displayTransform() const;
    float pageBindingRing() const;
};
