#pragma once

#include "MathDef.h"

/**
 * @brief Calculates normals for the given vertex and index data. Modifies vertices in place.
 * 
 * @param Vertex_count The number of vertices.
 * @param Vertices An array of vertices.
 * @param Index_count The number of indices.
 * @param Indices An array of vertices.
 */
void GeometryGenerateNormals(UInt32 VertexCount, Vertex3D* Vertices, UInt32 IndexCount, UInt32* Indices);

/**
 * @brief Calculates tangents for the given vertex and index data. Modifies vertices in place.
 * 
 * @param VertexCount The number of vertices.
 * @param Vertices An array of vertices.
 * @param IndexCount The number of indices.
 * @param Indices An array of vertices.
 */
void GeometryGenerateTangents(UInt32 VertexCount, Vertex3D* Vertices, UInt32 IndexCount, UInt32* Indices);