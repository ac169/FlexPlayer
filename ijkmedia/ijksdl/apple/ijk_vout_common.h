/*
 * ijk_vout_common.h
 *
 * Copyright (c) 2023 debugly <qianlongxu@gmail.com>
 *
 * This file is part of FlexPlayer.
 *
 * FlexPlayer is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * FlexPlayer is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with FlexPlayer; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

#ifndef FLSDL__IJKSDL_VOUT_COMMON_H
#define FLSDL__IJKSDL_VOUT_COMMON_H

#define FL_TransferFunction_ITU_R_2100_HLG CFSTR("ITU_R_2100_HLG")
#define FL_TransferFunction_SMPTE_ST_2084_PQ CFSTR("SMPTE_ST_2084_PQ")
#define FL_TransferFunction_SMPTE_ST_428_1 CFSTR("SMPTE_ST_428_1")
#define FL_TransferFunction_Linear CFSTR("Linear")

int is_videotoolbox_supported_av1(void);
int is_videotoolbox_supported_hevc(void);

#endif
