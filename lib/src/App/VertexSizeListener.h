#pragma once

class VertexSizeListener {
public:
    virtual ~VertexSizeListener() = default;
    virtual void vertexSizeChanged() = 0;
};
