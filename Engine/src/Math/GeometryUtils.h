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

/**
 * @brief De-duplicates vertices, leaving only unique ones. Leaves the original vertices array intact.
 * Allocates a new array in out_vertices. Modifies indices in-place. Original
 * vertex array should be freed by caller.
 *
 * @param VertexCount The number of vertices in the array.
 * @param Vertices The original array of vertices to be de-duplicated. Not modified.
 * @param IndexCount The number of indices in the array.
 * @param Indices The array of indices. Modified in-place as vertices are removed.
 * @param OutVertexCount A pointer to hold the final vertex count.
 * @param OutVertices A pointer to hold the array of de-duplicated vertices.
 */
void GeometryDeduplicateVertices(UInt32 VertexCount, Vertex3D* Vertices, UInt32 IndexCount, UInt32* Indices, UInt32* OutVertexCount, Vertex3D** OutVertices);