#pragma once

#ifndef COLUMNFAN_INCLUDED
#define COLUMNFAN_INCLUDED

#include "tcommon.h"

#undef DVAPI
#undef DVVAR
#ifdef TOONZLIB_EXPORTS
#define DVAPI DV_EXPORT_API
#define DVVAR DV_EXPORT_VAR
#else
#define DVAPI DV_IMPORT_API
#define DVVAR DV_IMPORT_VAR
#endif

class TOStream;
class TIStream;

//=============================================================================
//! The ColumnFan class is used to menage display columns.
/*!The class allows to fold a column by column index, deactivate(), to
   open folded columns, activate() and to know if column is folded or not,
   isActive().

   Class provides column layer-axis coordinate too.
   It's possible to know column index by column layer-axis coordinate,
   colToLayerAxis()
   and vice versa, layerAxisToCol().
*/
//=============================================================================

class DVAPI ColumnFan {
  class Column {
  public:
    bool m_active;
    int m_pos;
    bool m_visible;
    Column() : m_active(true), m_pos(0), m_visible(true) {}
  };
  std::vector<Column> m_columns;
  std::map<int, int> m_table;
  // Atrito Studio: columns shown in the row of another one (not saved)
  std::map<int, int> m_merged;
  // and columns with a size of their own (not saved either)
  std::map<int, int> m_sizes;
  int m_firstFreePos;
  int m_unfolded, m_folded;
  bool m_cameraActive;
  int m_cameraColumnDim;
  /*!
  Called by activate() and deactivate() to update columns coordinates.
  */
  void update();

public:
  /*!
Constructs a ColumnFan with default value.
*/
  ColumnFan();

  //! Adjust column sizes when switching orientation
  void setDimensions(int unfolded, int cameraColumn);

  /*!
Set column \b col not folded.
\sa deactivate() and isActive()
*/
  void activate(int col);
  /*!
Fold column \b col.
\sa activate() and isActive()
*/
  void deactivate(int col);
  /*!
Return true if column \b col is active, column is not folded, else return false.
\sa activate() and deactivate()
*/
  bool isActive(int col) const;

  /*!
Return column index of column in layer axis (x for vertical timeline, y for
horizontal).
\sa colToLayerAxis()
*/
  int layerAxisToCol(int layerAxis) const;
  /*!
Return layer coordinate (x for vertical timeline, y for horizontal)
of column identified by \b col.
\sa layerAxisToCol()
*/
  int colToLayerAxis(int col) const;

  void copyFoldedStateFrom(const ColumnFan &from);

  bool isEmpty() const;

  void saveData(TOStream &os);
  void loadData(TIStream &is);
  void saveVisibilityData(TOStream &os);
  void loadVisibilityData(TIStream &is);

  void rollLeftFoldedState(int index, int count);
  void rollRightFoldedState(int index, int count);

  void shiftFoldedStates(int index, int shift);

  void hide(int col);
  void show(int col);
  bool isVisible(int col) const;

  void initializeCol(int col);

  /*!
Show each column (key) in the place of another one (value). Not saved in the
scene. Return false if nothing changes.
*/
  bool setMergedColumns(const std::map<int, int> &merged, int columnCount);
  //! Gives some columns a size different from the others. Not saved.
  bool setSizes(const std::map<int, int> &sizes, int columnCount);
  //! The size of the place \b col is shown in
  int getSize(int col) const;
  //! The column whose place \b col is shown in: itself, if not merged
  int getShownColumn(int col) const;
};

#endif
