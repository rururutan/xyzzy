#pragma once

// The bitmap file contains a horizontal strip of 16 x 15 pixel cells.
bool resize_toolbar (HWND, HBITMAP, int dpi, COLORREF mask, HIMAGELIST &);

HIMAGELIST scale_list_images (HBITMAP, int cell, int dpi, COLORREF);
HIMAGELIST load_list_images (HINSTANCE, int id, int cell, int dpi, COLORREF);
