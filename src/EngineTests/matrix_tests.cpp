// Matrix math (src/zlib/matrix.h): what every ship, camera and effect is placed with.
#include <matrix.h>
#include <vector.h>
#include "doctest/doctest.h"

static void CheckVector(const Vector& vec, float x, float y, float z)
{
  CHECK(vec.X() == doctest::Approx(x));
  CHECK(vec.Y() == doctest::Approx(y));
  CHECK(vec.Z() == doctest::Approx(z));
}

TEST_SUITE("Matrix math")
{
  TEST_CASE("the identity matrix leaves a point where it is")
  {
    CheckVector(Matrix::GetIdentity().Transform(Vector(1, -2, 3)), 1, -2, 3);
  }

  TEST_CASE("a move, a scale and a quarter turn do what they say")
  {
    Matrix mat;
    CheckVector(mat.SetTranslate(Vector(10, 20, 30)).Transform(Vector(1, 2, 3)), 11, 22, 33);
    CheckVector(mat.SetScale(2).Transform(Vector(1, 2, 3)), 2, 4, 6);
    CheckVector(mat.SetRotateZ(3.14159265f / 2).Transform(Vector(1, 0, 5)), 0, 1, 5);
  }

  TEST_CASE("SetMultiply does its first matrix first, and its second one after that")
  {
    Matrix scale, move, both;
    scale.SetScale(2);
    move.SetTranslate(Vector(1, 0, 0));

    both.SetMultiply(scale, move);
    CheckVector(both.Transform(Vector(1, 1, 1)), 3, 2, 2);
    both.SetMultiply(move, scale);
    CheckVector(both.Transform(Vector(1, 1, 1)), 4, 2, 2);
  }

  TEST_CASE("an inverse undoes its matrix")
  {
    Matrix mat, inverse;
    mat.SetRotateZ(0.7f).Scale(3).Translate(Vector(4, -5, 6));
    inverse.SetInverse(mat);
    CheckVector(inverse.Transform(mat.Transform(Vector(7, 8, 9))), 7, 8, 9);
  }
}
