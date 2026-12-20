#pragma once
namespace bc {
// Set once before constructing the dock or starting any background work.
inline bool japanese = true;
inline const char *loc(const char *ja, const char *en)
{
	return japanese ? ja : en;
}
} // namespace bc
