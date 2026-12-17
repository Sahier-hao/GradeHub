// ============================================================
//  DemoData.h
//  说明：可手算的演示数据。两个班、两场学期、三门科目；
//        软件2602 第一学期数学刻意设置为 80、80、59、未录入，
//        用于验收 1、1、3 名次、平均分 73、及格率 66.7%。
// ============================================================

#ifndef GRADEHUB_DATA_DEMODATA_H
#define GRADEHUB_DATA_DEMODATA_H

#include "../model/Entities.h"

namespace gradehub
{
namespace demo
{

void seed(RepositoryData &data);

} // namespace demo
} // namespace gradehub

#endif // GRADEHUB_DATA_DEMODATA_H
