#include "golem_pch.hpp"
#include "../includes/MapEngine/C2DVector.h"

namespace Map
{

G2DVector::G2DVector()
{
    Set(0.f, 0.f);
}

G2DVector::G2DVector(REAL32 in_fX, REAL32 in_fY)
{
    Set(in_fX, in_fY);
}

G2DVector::G2DVector(const GPoint& in_Point)
{
    Set(in_Point);
}

G2DVector::G2DVector(const GPoint& in_FromPoint, const GPoint& in_ToPoint)
{
    Set(in_FromPoint, in_ToPoint);
}

void G2DVector::Set(REAL32 in_fX, REAL32 in_fY)
{
    X = in_fX;
    Y = in_fY;
}

void G2DVector::Set(const GPoint& in_Point)
{
    Set(in_Point.X, in_Point.Y);
}

void G2DVector::Set(const GPoint& in_FromPoint, const GPoint& in_ToPoint)
{
    Set(in_ToPoint.X - in_FromPoint.X, in_ToPoint.Y - in_FromPoint.Y);
}

REAL32 G2DVector::Magnitude() const
{
    return sqrt(MagnitudeSquared());
}

REAL32 G2DVector::MagnitudeSquared() const
{
    return X * X + Y * Y;
}

REAL32 G2DVector::InnerProduct(const G2DVector& in_A, const G2DVector& in_B)
{
    return in_A.X * in_B.X + in_A.Y * in_B.Y;
}

REAL32 G2DVector::CrossProduct(const G2DVector& in_A, const G2DVector& in_B)
{
    return in_A.X * in_B.Y - in_A.Y * in_B.X;
}

REAL32 G2DVector::Angle(const G2DVector& in_A, const G2DVector& in_B)
{
    REAL32 argument = InnerProduct(in_A, in_B) / (in_A.Magnitude() * in_B.Magnitude());
    if (argument > 1.f)
        argument = 1.f;
    else if (argument < -1.f)
        argument = -1.f;

    const REAL32 angle = acos(argument);
    return CrossProduct(in_A, in_B) >= 0.f ? angle : -angle;
}

G2DVector G2DVector::operator+(const G2DVector& in_Vector) const
{
    return G2DVector(X + in_Vector.X, Y + in_Vector.Y);
}

G2DVector G2DVector::operator-(const G2DVector& in_Vector) const
{
    return G2DVector(X - in_Vector.X, Y - in_Vector.Y);
}

G2DVector G2DVector::operator*(REAL32 in_fMultiplier) const
{
    return G2DVector(X * in_fMultiplier, Y * in_fMultiplier);
}

G2DVector G2DVector::operator/(REAL32 in_fDivider) const
{
    const REAL64 l_fInverse = 1.0 / in_fDivider;
    return G2DVector((REAL32)(X * l_fInverse), (REAL32)(Y * l_fInverse));
}

G2DVector& G2DVector::operator=(const G2DVector& in_Vector)
{
    X = in_Vector.X;
    Y = in_Vector.Y;
    return *this;
}

G2DVector& G2DVector::operator+=(const G2DVector& in_Vector)
{
    X += in_Vector.X;
    Y += in_Vector.Y;
    return *this;
}

G2DVector& G2DVector::operator-=(const G2DVector& in_Vector)
{
    X -= in_Vector.X;
    Y -= in_Vector.Y;
    return *this;
}

G2DVector& G2DVector::operator*=(REAL32 in_fMultiplier)
{
    X *= in_fMultiplier;
    Y *= in_fMultiplier;
    return *this;
}

G2DVector& G2DVector::operator/=(REAL32 in_fDivider)
{
    const REAL64 l_fInverse = 1.0 / in_fDivider;
    X = (REAL32)(X * l_fInverse);
    Y = (REAL32)(Y * l_fInverse);
    return *this;
}

bool G2DVector::operator==(const G2DVector& in_Vector) const
{
    return X == in_Vector.X && Y == in_Vector.Y;
}

bool G2DVector::operator!=(const G2DVector& in_Vector) const
{
    return X != in_Vector.X || Y != in_Vector.Y;
}

}
