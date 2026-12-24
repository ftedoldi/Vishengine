#pragma once

#include <glm/vec3.hpp>

namespace Math {

#pragma region Distances

/**
 * \brief Finds how far a point is from a segment.
 * \param point The point.
 * \param from An end of the segment.
 * \param to The other end of the segment. It may be in the same place.
 * \return The distance to the nearest point of the segment.
 */
[[nodiscard]] float FindDistanceToSegment(glm::vec3 point, glm::vec3 from, glm::vec3 to);

/**
 * \brief Finds how far a point is from a segment, squared. Faster than the distance, for who only compares it.
 * \param point The point.
 * \param start Where the segment starts.
 * \param motion The way from the start of the segment to its end. It may be zero.
 * \return The square of the distance to the nearest point of the segment.
 */
[[nodiscard]] float FindSquaredDistanceToSegment(glm::vec3 point, glm::vec3 start, glm::vec3 motion);

/**
 * \brief Finds the closest that two points get, each anywhere on its segment: the distance of two paths, not of two
 *  things that go along them together.
 * \param startA Where the first segment starts.
 * \param motionA The way from the start of the first segment to its end. It may be zero.
 * \param startB Where the second segment starts.
 * \param motionB The way from the start of the second segment to its end. It may be zero.
 * \return The distance. Of segments that are nearly parallel it may be too large, by 0.0005 times the length of the
 *  first at the most.
 */
[[nodiscard]] float FindDistanceBetweenSegments(glm::vec3 startA, glm::vec3 motionA, glm::vec3 startB, glm::vec3 motionB);

/**
 * \brief Finds how far a point is from a box, squared.
 * \param point The point.
 * \param lower The corner of the box with the smallest coordinates.
 * \param upper The corner of the box with the largest coordinates.
 * \return The square of the distance to the nearest point of the box, 0 inside it.
 */
[[nodiscard]] float FindSquaredDistanceToBox(glm::vec3 point, glm::vec3 lower, glm::vec3 upper);

#pragma endregion

#pragma region Closest points

/**
 * \brief Finds the point of a triangle that is the nearest to another point.
 * \param point The point to be near to.
 * \param a The first corner of the triangle.
 * \param b The second corner of the triangle.
 * \param c The third corner of the triangle.
 * \return The nearest point: one of the corners, or a point of the sides or of the inside.
 */
[[nodiscard]] glm::vec3 FindClosestPointOnTriangle(glm::vec3 point, glm::vec3 a, glm::vec3 b, glm::vec3 c);

#pragma endregion

/**
 * \brief Finds the largest component of a vector, such as the axis along which a box is the longest.
 * \param vector The vector. A negative component is less than a positive one.
 * \return The index of the component: the last one, when several are as large.
 */
[[nodiscard]] glm::length_t FindLargestComponent(glm::vec3 vector);

/**
 * \brief Divides a vector by another, component by component, such as to undo a scale.
 * \param vector The vector.
 * \param divisor What to divide it by.
 * \return The result, 0 where the divisor is: something without size along an axis has nothing there.
 */
[[nodiscard]] glm::vec3 DivideOrZero(glm::vec3 vector, glm::vec3 divisor);

}
