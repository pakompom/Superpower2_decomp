#include "golem_pch.hpp"

namespace Hector
{
   template<class T>
   GSymmetricMatrix<T>::GSymmetricMatrix(UINT32 in_iDimension)
   {
      m_iMatrixArraySize = 0;
      m_iMatrixDimension = 0;
      m_pMatrix = NULL;
      if(in_iDimension)
      {
         m_iMatrixDimension = in_iDimension;
         m_iMatrixArraySize = in_iDimension * (in_iDimension - 1) / 2;
         m_pMatrix = new T[m_iMatrixArraySize];
      }
   }

   template<class T>
   GSymmetricMatrix<T>::GSymmetricMatrix(const GSymmetricMatrix<T>& in_Original)
   {
      *this = in_Original;
   }

   template<class T>
   GSymmetricMatrix<T>::~GSymmetricMatrix()
   {
      SAFE_DELETE_ARRAY(m_pMatrix);
   }

   template<class T>
   void GSymmetricMatrix<T>::ClearTo(const T& in_Value)
   {
      Memory::Fill(m_pMatrix, in_Value, m_iMatrixArraySize);
   }

   template<class T>
   void GSymmetricMatrix<T>::Resize(UINT32 in_iNewDimension)
   {
      if(in_iNewDimension != m_iMatrixDimension)
      {
         SAFE_DELETE_ARRAY(m_pMatrix);
         m_iMatrixArraySize = in_iNewDimension * (in_iNewDimension - 1) / 2;
         m_iMatrixDimension = in_iNewDimension;
         m_pMatrix = new T[m_iMatrixArraySize];
      }
   }

   template<class T>
   T& GSymmetricMatrix<T>::ElementAt(UINT32 in_iX, UINT32 in_iY)
   {
      if(in_iX < in_iY)
      {
         UINT32 l_iTemp = in_iX;
         in_iX = in_iY;
         in_iY = l_iTemp;
      }
      return m_pMatrix[in_iY + in_iX * (in_iX - 1) / 2];
   }

   template<class T>
   bool GSymmetricMatrix<T>::CoordinatesValid(UINT32 in_iX, UINT32 in_iY)
   {
      if(in_iX < m_iMatrixDimension && in_iY < m_iMatrixDimension && in_iX != in_iY)
         return true;
      return false;
   }

   template<class T>
   void GSymmetricMatrix<T>::Set(UINT32 in_iX, UINT32 in_iY, const T& in_Value)
   {
      assert(CoordinatesValid(in_iX, in_iY));
      ElementAt(in_iX, in_iY) = in_Value;
   }

   template<class T>
   const T& GSymmetricMatrix<T>::Get(UINT32 in_iX, UINT32 in_iY)
   {
      assert(CoordinatesValid(in_iX, in_iY));
      return ElementAt(in_iX, in_iY);
   }

   template<class T>
   GSymmetricMatrix<T>& GSymmetricMatrix<T>::operator=(const GSymmetricMatrix<T>& in_Other)
   {
      // BUG: Scalar delete on an array. The copy constructor also arrives here with m_pMatrix uninitialized.
      SAFE_DELETE(m_pMatrix);
      m_iMatrixArraySize = 0;
      m_iMatrixDimension = 0;
      Resize(in_Other.m_iMatrixDimension);
      Memory::Copy(m_pMatrix, in_Other.m_pMatrix, m_iMatrixArraySize);
      return *this;
   }

   template<class T>
   bool GSymmetricMatrix<T>::Serialize(GIBuffer& out_Buffer) const
   {
      out_Buffer << m_iMatrixArraySize << m_iMatrixDimension;
      out_Buffer.push(reinterpret_cast<const INT8*>(m_pMatrix), sizeof(T) * m_iMatrixArraySize);
      return true;
   }

   template<class T>
   bool GSymmetricMatrix<T>::Unserialize(GOBuffer& in_Buffer)
   {
      in_Buffer >> m_iMatrixArraySize >> m_iMatrixDimension;
      SAFE_DELETE_ARRAY(m_pMatrix);
      m_pMatrix = new T[m_iMatrixArraySize];
      in_Buffer.pop(reinterpret_cast<INT8*>(m_pMatrix), sizeof(T) * m_iMatrixArraySize);
      return true;
   }

   template class GSymmetricMatrix<REAL32>;
}
