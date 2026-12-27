#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"

namespace Map
{

GPixelCoord::GPixelCoord()
{
   Set(0, 0);
}

GPixelCoord::GPixelCoord(UINT32 in_iRow, UINT32 in_iCol)
{
   Set(in_iRow, in_iCol);
}

void GPixelCoord::Set(UINT32 in_iRow, UINT32 in_iCol)
{
   Row = in_iRow;
   Col = in_iCol;
}

bool GPixelCoord::operator==(const GPixelCoord& in_Other) const
{
   return Row == in_Other.Row && Col == in_Other.Col;
}

bool GPixelCoord::operator!=(const GPixelCoord& in_Other) const
{
   return Row != in_Other.Row || Col != in_Other.Col;
}

bool GPixelCoord::operator<(const GPixelCoord& in_Other) const
{
   return Row < in_Other.Row || (Row == in_Other.Row && Col < in_Other.Col);
}

GPixelCoord GPixelCoord::operator+(const GPixelCoord& in_Other) const
{
   return GPixelCoord(Row + in_Other.Row, Col + in_Other.Col);
}

GPixelCoord GPixelCoord::operator-(const GPixelCoord& in_Other) const
{
   return GPixelCoord(Row - in_Other.Row, Col - in_Other.Col);
}

GPixelCoord::operator size_t() const
{
   return Row + Col;
}

GRasterCoord::GRasterCoord()
{
   Set(0.f, 0.f);
}

GRasterCoord::GRasterCoord(REAL32 in_VPos, REAL32 in_HPos)
{
   Set(in_VPos, in_HPos);
}

void GRasterCoord::Set(REAL32 in_VPos, REAL32 in_HPos)
{
   VPos = in_VPos;
   HPos = in_HPos;
}

bool GRasterCoord::operator==(const GRasterCoord& in_Other) const
{
   return VPos == in_Other.VPos && HPos == in_Other.HPos;
}

bool GRasterCoord::operator!=(const GRasterCoord& in_Other) const
{
   return VPos != in_Other.VPos || HPos != in_Other.HPos;
}

GPoint::GPoint()
{
   Set(0.f, 0.f);
}

GPoint::GPoint(REAL32 in_fX, REAL32 in_fY)
{
   Set(in_fX, in_fY);
}

void GPoint::Set(REAL32 in_fX, REAL32 in_fY)
{
   X = in_fX;
   Y = in_fY;
}

bool GPoint::operator==(const GPoint& in_Other) const
{
   return X == in_Other.X && Y == in_Other.Y;
}

bool GPoint::operator!=(const GPoint& in_Other) const
{
   return X != in_Other.X || Y != in_Other.Y;
}

bool GPoint::operator<(const GPoint& in_Other) const
{
   return X < in_Other.X || (X == in_Other.X && Y < in_Other.Y);
}

GBox::GBox()
{
   Set(0.f, 0.f, 0.f, 0.f);
}

GBox::GBox(REAL32 in_Xmin, REAL32 in_Xmax, REAL32 in_Ymin, REAL32 in_Ymax)
{
   Set(in_Xmin, in_Xmax, in_Ymin, in_Ymax);
}

GBox::GBox(const GPoint& in_Point1, const GPoint& in_Point2)
{
   if(in_Point1.X > in_Point2.X)
   {
      Xmin = in_Point2.X;
      Xmax = in_Point1.X;
   }
   else
   {
      Xmin = in_Point1.X;
      Xmax = in_Point2.X;
   }
   if(in_Point1.Y > in_Point2.Y)
   {
      Ymin = in_Point2.Y;
      Ymax = in_Point1.Y;
   }
   else
   {
      Ymin = in_Point1.Y;
      Ymax = in_Point2.Y;
   }
}

void GBox::Set(REAL32 in_Xmin, REAL32 in_Xmax, REAL32 in_Ymin, REAL32 in_Ymax)
{
   Xmin = in_Xmin;
   Xmax = in_Xmax;
   Ymin = in_Ymin;
   Ymax = in_Ymax;
}

REAL32 GBox::Width() const
{
   return Xmax - Xmin;
}

REAL32 GBox::Height() const
{
   return Ymax - Ymin;
}

bool GBox::Contains(const GPoint& in_Point) const
{
   return in_Point.X >= Xmin && in_Point.X <= Xmax && in_Point.Y >= Ymin && in_Point.Y <= Ymax;
}

bool GBox::Overlaps(const GBox& in_Other) const
{
   return !(Xmin > in_Other.Xmax || Xmax < in_Other.Xmin
         || Ymin > in_Other.Ymax || Ymax < in_Other.Ymin);
}

GPoint GBox::UpperLeftCorner() const
{
   return GPoint(Xmin, Ymax);
}

GPoint GBox::UpperRightCorner() const
{
   return GPoint(Xmax, Ymax);
}

GPoint GBox::LowerLeftCorner() const
{
   return GPoint(Xmin, Ymin);
}

GPoint GBox::LowerRightCorner() const
{
   return GPoint(Xmax, Ymin);
}

bool GBox::operator==(const GBox& in_Other) const
{
   return Xmin == in_Other.Xmin && Xmax == in_Other.Xmax
      && Ymin == in_Other.Ymin && Ymax == in_Other.Ymax;
}

bool GBox::operator!=(const GBox& in_Other) const
{
   return Xmin != in_Other.Xmin || Xmax != in_Other.Xmax
      || Ymin != in_Other.Ymin || Ymax != in_Other.Ymax;
}

GLineSegment::GLineSegment()
{
}

GLineSegment::GLineSegment(const GPoint& in_Point1, const GPoint& in_Point2)
{
   Set(in_Point1, in_Point2);
}

void GLineSegment::Set(const GPoint& in_Point1, const GPoint& in_Point2)
{
   Point1 = in_Point1;
   Point2 = in_Point2;
}

bool GLineSegment::Contains(const GPoint& in_Point) const
{
   if(Orientation(Point1, Point2, in_Point) != COLLINEAR)
      return false;

   if(IsVertical())
      return NumberIsBetween(in_Point.Y, Point1.Y, Point2.Y);
   return NumberIsBetween(in_Point.X, Point1.X, Point2.X);
}

bool GLineSegment::Crosses(const GLineSegment& in_OtherSegment) const
{
   const GPoint& l_Third = in_OtherSegment.Point1;
   const GPoint& l_Fourth = in_OtherSegment.Point2;
   const EOrientation l_FirstOrientation = Orientation(Point1, Point2, l_Third);
   const EOrientation l_SecondOrientation = Orientation(Point1, Point2, l_Fourth);
   const EOrientation l_ThirdOrientation = Orientation(l_Third, l_Fourth, Point1);
   const EOrientation l_FourthOrientation = Orientation(l_Third, l_Fourth, Point2);

   if(l_FirstOrientation == COLLINEAR && l_SecondOrientation == COLLINEAR)
   {
      return l_ThirdOrientation == COLLINEAR && l_FourthOrientation == COLLINEAR
         && (NumberIsBetween(Point1.X, l_Third.X, l_Fourth.X)
            || NumberIsBetween(Point2.X, l_Third.X, l_Fourth.X))
         && (NumberIsBetween(Point1.Y, l_Third.Y, l_Fourth.Y)
            || NumberIsBetween(Point2.Y, l_Third.Y, l_Fourth.Y));
   }
   return l_FirstOrientation != l_SecondOrientation && l_ThirdOrientation != l_FourthOrientation;
}

bool GLineSegment::IsHorizontal() const
{
   return Point1.Y == Point2.Y;
}

bool GLineSegment::IsVertical() const
{
   return Point1.X == Point2.X;
}

GBox GLineSegment::BoundingBox() const
{
   return GBox(Point1, Point2);
}

GLine::GLine()
{
   Set(0.f, 0.f, false, 0.f);
}

GLine::GLine(REAL32 in_fSlope, REAL32 in_fYIntercept, bool in_bVertical, REAL32 in_fVerticalX)
{
   Set(in_fSlope, in_fYIntercept, in_bVertical, in_fVerticalX);
}

GLine::GLine(const GPoint& in_Point1, const GPoint& in_Point2)
{
   if(in_Point1.X == in_Point2.X)
   {
      Vertical = true;
      VerticalX = in_Point1.X;
   }
   else
   {
      Vertical = false;
      Slope = (in_Point1.Y - in_Point2.Y) / (in_Point1.X - in_Point2.X);
      YIntercept = in_Point1.Y - Slope * in_Point1.X;
   }
}

GLine::GLine(const GLineSegment& in_Segment)
{
   *this = GLine(in_Segment.Point1, in_Segment.Point2);
}

void GLine::Set(REAL32 in_fSlope, REAL32 in_fYIntercept, bool in_bVertical, REAL32 in_fVerticalX)
{
   Slope = in_fSlope;
   YIntercept = in_fYIntercept;
   Vertical = in_bVertical;
   VerticalX = in_fVerticalX;
}

bool GLine::Contains(const GPoint& in_Point) const
{
   if(Vertical)
      return in_Point.X == VerticalX;
   return in_Point.Y == GetY(in_Point.X);
}

REAL32 GLine::GetY(REAL32 in_fX) const
{
   return in_fX * Slope + YIntercept;
}

REAL32 GLine::GetX(REAL32 in_fY) const
{
   return Vertical ? VerticalX : (in_fY - YIntercept) / Slope;
}

GCellPosition::GCellPosition()
{
   Set(0, 0);
}

GCellPosition::GCellPosition(UINT32 in_iRow, UINT32 in_iCol)
{
   Set(in_iRow, in_iCol);
}

void GCellPosition::Set(UINT32 in_iRow, UINT32 in_iCol)
{
   Row = in_iRow;
   Col = in_iCol;
}

GSpatialIndex::GSpatialIndex()
{
   Clear();
}

GSpatialIndexCell& GSpatialIndex::operator[](const GCellPosition& in_CellPosition) const
{
   return Cells[in_CellPosition.Row * NbCellCols + in_CellPosition.Col];
}

void GSpatialIndex::Clear()
{
   Cells.Clear();
   NbCellCols = 0;
   NbCellRows = 0;
}

REAL32 Round(REAL32 in_fParam)
{
   if(in_fParam - floor(in_fParam) < 0.5)
      return (REAL32)floor(in_fParam);
   return (REAL32)ceil(in_fParam);
}

bool NumberIsBetween(REAL32 in_fNumber, REAL32 in_fBoundary1, REAL32 in_fBoundary2)
{
   if(in_fBoundary1 > in_fBoundary2)
      swap(in_fBoundary1, in_fBoundary2);
   return in_fNumber >= in_fBoundary1 && in_fNumber <= in_fBoundary2;
}

REAL32 SignedArea(const GPoint& in_Point1, const GPoint& in_Point2, const GPoint& in_Point3)
{
   return in_Point1.X * in_Point2.Y - in_Point1.Y * in_Point2.X
      + in_Point1.Y * in_Point3.X - in_Point1.X * in_Point3.Y
      + in_Point3.Y * in_Point2.X - in_Point3.X * in_Point2.Y;
}

EOrientation Orientation(const GPoint& in_Point1, const GPoint& in_Point2, const GPoint& in_Point3)
{
   const REAL32 l_fArea = SignedArea(in_Point1, in_Point2, in_Point3);
   if(l_fArea > 0.f)
      return COUNTERCLOCKWISE;
   if(l_fArea < 0.f)
      return CLOCKWISE;
   return COLLINEAR;
}

GPoint LineIntersection(const GPoint& A1, const GPoint& A2, const GPoint& B1, const GPoint& B2)
{
   const REAL32 fAlongA = ((A1.Y - B1.Y) * (B2.X - B1.X) - (A1.X - B1.X) * (B2.Y - B1.Y))
                        / ((A2.X - A1.X) * (B2.Y - B1.Y) - (A2.Y - A1.Y) * (B2.X - B1.X));
   return GPoint(A1.X + fAlongA * (A2.X - A1.X), A1.Y + fAlongA * (A2.Y - A1.Y));
}

}
