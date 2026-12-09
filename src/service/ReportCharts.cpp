// ============================================================
//  ReportCharts.cpp
//  说明：SVG 图表绘制。饼图、柱状图和趋势折线都直接消费服务层
//        已经算好的 Distribution / ClassTrend / StudentTrend。
// ============================================================

#include "ReportService.h"

#include "../core/TextUtil.h"
#include "ReportHtmlUtil.h"

#include <cmath>
#include <map>
#include <sstream>
#include <vector>

namespace gradehub
{

namespace
{

const double kPi = 3.14159265358979323846;

} // namespace

std::string ReportService::pieSvg(const Distribution &distribution) const
{
    std::ostringstream svg;
    svg << "<svg viewBox=\"0 0 760 360\" role=\"img\" "
        << "aria-label=\"成绩分布饼图\" style=\"width:100%;height:auto\">\n";
    svg << "<title>成绩分布饼图</title>\n";

    const double cx = 190.0;
    const double cy = 180.0;
    const double r = 128.0;
    int total = distribution.total();

    if (total == 0)
    {
        svg << "<circle cx=\"" << reporthtml::coord(cx) << "\" cy=\""
            << reporthtml::coord(cy) << "\" r=\"" << reporthtml::coord(r)
            << "\" fill=\"#e7ecf4\"/>\n"
            << "<text x=\"" << reporthtml::coord(cx) << "\" y=\""
            << reporthtml::coord(cy)
            << "\" text-anchor=\"middle\" dominant-baseline=\"middle\" "
            << "fill=\"#6b7a90\" font-size=\"15\">无有效成绩</text>\n";
    }
    else
    {
        double start = 0.0;
        for (int i = 0; i < 5; ++i)
        {
            int count = distribution[i];
            if (count == 0)
                continue;

            double sweep = 360.0 * count / total;
            double end = start + sweep;

            if (count == total)
            {
                svg << "<circle cx=\"" << reporthtml::coord(cx) << "\" cy=\""
                    << reporthtml::coord(cy) << "\" r=\"" << reporthtml::coord(r)
                    << "\" fill=\"" << reporthtml::colorAt(i) << "\"/>\n";
            }
            else
            {
                double a1 = (start - 90.0) * kPi / 180.0;
                double a2 = (end - 90.0) * kPi / 180.0;
                double x1 = cx + r * std::cos(a1);
                double y1 = cy + r * std::sin(a1);
                double x2 = cx + r * std::cos(a2);
                double y2 = cy + r * std::sin(a2);
                int largeArc = sweep > 180.0 ? 1 : 0;
                svg << "<path d=\"M " << reporthtml::coord(cx) << " "
                    << reporthtml::coord(cy) << " L " << reporthtml::coord(x1)
                    << " " << reporthtml::coord(y1) << " A "
                    << reporthtml::coord(r) << " " << reporthtml::coord(r)
                    << " 0 " << largeArc << " 1 " << reporthtml::coord(x2)
                    << " " << reporthtml::coord(y2) << " Z\" fill=\""
                    << reporthtml::colorAt(i)
                    << "\" stroke=\"#ffffff\" stroke-width=\"2\"/>\n";
            }

            if (sweep >= 16.0)
            {
                double mid = (start + end) / 2.0;
                double angle = (mid - 90.0) * kPi / 180.0;
                double lx = cx + r * 0.62 * std::cos(angle);
                double ly = cy + r * 0.62 * std::sin(angle);
                svg << "<text x=\"" << reporthtml::coord(lx) << "\" y=\""
                    << reporthtml::coord(ly)
                    << "\" text-anchor=\"middle\" dominant-baseline=\"middle\" "
                    << "fill=\"#ffffff\" font-size=\"13\" font-weight=\"700\">"
                    << reporthtml::percentText(count, total) << "</text>\n";
            }

            start = end;
        }
    }

    // 图例
    for (int i = 0; i < 5; ++i)
    {
        double y = 44.0 + i * 56.0;
        svg << "<rect x=\"410\" y=\"" << reporthtml::coord(y)
            << "\" width=\"15\" height=\"15\" "
            << "rx=\"3\" fill=\"" << reporthtml::colorAt(i) << "\"/>\n"
            << "<text x=\"436\" y=\"" << reporthtml::coord(y + 12)
            << "\" font-size=\"14\" fill=\"#2a3a52\">"
            << reporthtml::bandLabel(i) << "</text>\n"
            << "<text x=\"536\" y=\"" << reporthtml::coord(y + 12)
            << "\" font-size=\"14\" fill=\"#5d6b80\">" << distribution[i]
            << " 人</text>\n"
            << "<text x=\"626\" y=\"" << reporthtml::coord(y + 12)
            << "\" font-size=\"14\" fill=\"#5d6b80\">"
            << reporthtml::percentText(distribution[i], total) << "</text>\n";
    }

    svg << "</svg>\n";
    return svg.str();
}

std::string ReportService::barSvg(const Distribution &distribution) const
{
    std::ostringstream svg;
    svg << "<svg viewBox=\"0 0 720 360\" role=\"img\" "
        << "aria-label=\"分数段柱状图\" style=\"width:100%;height:auto\">\n";
    svg << "<title>分数段柱状图</title>\n";

    int maxCount = 0;
    for (int i = 0; i < 5; ++i)
        if (distribution[i] > maxCount)
            maxCount = distribution[i];

    int step = (maxCount + 3) / 4;
    if (step < 1)
        step = 1;
    int top = step * 4;

    const double left = 64.0;
    const double right = 696.0;
    const double plotTop = 34.0;
    const double plotBottom = 300.0;
    const double plotHeight = plotBottom - plotTop;
    const double bandWidth = (right - left) / 5.0;

    for (int i = 0; i <= 4; ++i)
    {
        int value = i * step;
        double y = plotBottom - static_cast<double>(value) / top * plotHeight;
        svg << "<line x1=\"" << reporthtml::coord(left) << "\" y1=\""
            << reporthtml::coord(y) << "\" x2=\"" << reporthtml::coord(right)
            << "\" y2=\"" << reporthtml::coord(y)
            << "\" stroke=\"#e4eaf3\" stroke-width=\"1\"/>\n"
            << "<text x=\"" << reporthtml::coord(left - 10) << "\" y=\""
            << reporthtml::coord(y + 4)
            << "\" text-anchor=\"end\" font-size=\"12\" fill=\"#6b7a90\">"
            << value << "</text>\n";
    }

    for (int i = 0; i < 5; ++i)
    {
        int count = distribution[i];
        double barHeight = static_cast<double>(count) / top * plotHeight;
        double y = plotBottom - barHeight;
        double x = left + i * bandWidth + (bandWidth - 64.0) / 2.0;
        double center = left + i * bandWidth + bandWidth / 2.0;

        svg << "<rect x=\"" << reporthtml::coord(x) << "\" y=\""
            << reporthtml::coord(y) << "\" width=\"64\" height=\""
            << reporthtml::coord(barHeight) << "\" rx=\"5\" fill=\""
            << reporthtml::colorAt(i) << "\"/>\n"
            << "<text x=\"" << reporthtml::coord(center) << "\" y=\""
            << reporthtml::coord(y - 8)
            << "\" text-anchor=\"middle\" font-size=\"13\" font-weight=\"700\" "
            << "fill=\"#2a3a52\">" << count << "</text>\n"
            << "<text x=\"" << reporthtml::coord(center) << "\" y=\""
            << reporthtml::coord(plotBottom + 22)
            << "\" text-anchor=\"middle\" font-size=\"13\" fill=\"#5d6b80\">"
            << reporthtml::bandLabel(i) << "</text>\n";
    }

    svg << "<text x=\"" << reporthtml::coord(left) << "\" y=\"20\" font-size=\"12\" "
        << "fill=\"#6b7a90\">人数</text>\n";
    svg << "</svg>\n";
    return svg.str();
}

std::string ReportService::lineChartSvg(const ClassTrend &classTrend,
                                        const StudentTrend *studentTrend) const
{
    if (classTrend.points.empty())
        return "<p class=\"sub\">暂无趋势数据</p>";

    std::ostringstream svg;
    svg << "<svg viewBox=\"0 0 760 380\" role=\"img\" "
        << "aria-label=\"成绩趋势折线图\" style=\"width:100%;height:auto\">\n";
    svg << "<title>成绩趋势折线图</title>\n";

    const double left = 64.0;
    const double right = 720.0;
    const double plotTop = 46.0;
    const double plotBottom = 300.0;
    const double plotHeight = plotBottom - plotTop;
    const double plotWidth = right - left;
    size_t n = classTrend.points.size();

    for (int i = 0; i <= 5; ++i)
    {
        int value = i * 20;
        double y = plotBottom - static_cast<double>(value) / 100.0 * plotHeight;
        svg << "<line x1=\"" << reporthtml::coord(left) << "\" y1=\""
            << reporthtml::coord(y) << "\" x2=\"" << reporthtml::coord(right)
            << "\" y2=\"" << reporthtml::coord(y)
            << "\" stroke=\"#e4eaf3\" stroke-width=\"1\"/>\n"
            << "<text x=\"" << reporthtml::coord(left - 10) << "\" y=\""
            << reporthtml::coord(y + 4)
            << "\" text-anchor=\"end\" font-size=\"12\" fill=\"#6b7a90\">"
            << value << "</text>\n";
    }

    std::map<std::string, size_t> indexOf;
    std::vector<std::string> classSegments;
    std::ostringstream classSegment;
    bool hasClassPoint = false;
    for (size_t i = 0; i < n; ++i)
    {
        const TrendPoint &p = classTrend.points[i];
        indexOf[p.examId] = i;
        double x = (n == 1) ? (left + right) / 2.0
                            : left + plotWidth * i / static_cast<double>(n - 1);
        double y = plotBottom - p.classAverage / 100.0 * plotHeight;
        if (p.hasClassAverage)
        {
            classSegment << reporthtml::coord(x) << ","
                         << reporthtml::coord(y) << " ";
            hasClassPoint = true;
            std::string anchor = "middle";
            double labelX = x;
            if (n > 1 && i == 0)
            {
                anchor = "start";
                labelX = x + 10;
            }
            else if (n > 1 && i + 1 == n)
            {
                anchor = "end";
                labelX = x - 10;
            }
            svg << "<circle cx=\"" << reporthtml::coord(x) << "\" cy=\""
                << reporthtml::coord(y)
                << "\" r=\"5\" fill=\"#e8952e\" stroke=\"#ffffff\" stroke-width=\"2\"/>\n"
                << "<text x=\"" << reporthtml::coord(labelX) << "\" y=\""
                << reporthtml::coord(y - 12) << "\" text-anchor=\"" << anchor
                << "\" font-size=\"12\" fill=\"#9a5b05\">"
                << formatFixed(p.classAverage, 1) << "</text>\n";
        }
        else if (hasClassPoint)
        {
            classSegments.push_back(classSegment.str());
            classSegment.str("");
            classSegment.clear();
            hasClassPoint = false;
        }

        svg << "<text x=\"" << reporthtml::coord(x) << "\" y=\""
            << reporthtml::coord(plotBottom + 24)
            << "\" text-anchor=\"middle\" font-size=\"12\" fill=\"#2a3a52\">"
            << escapeHtml(reporthtml::shortExamName(p.examName)) << "</text>\n"
            << "<text x=\"" << reporthtml::coord(x) << "\" y=\""
            << reporthtml::coord(plotBottom + 40)
            << "\" text-anchor=\"middle\" font-size=\"11\" fill=\"#8b98aa\">"
            << escapeHtml(p.examDate) << "</text>\n";
    }

    if (hasClassPoint)
        classSegments.push_back(classSegment.str());
    for (size_t i = 0; i < classSegments.size(); ++i)
    {
        svg << "<polyline points=\"" << classSegments[i]
            << "\" fill=\"none\" stroke=\"#e8952e\" stroke-width=\"2.5\" "
            << "stroke-dasharray=\"7 5\"/>\n";
    }

    if (studentTrend != 0)
    {
        // 学生成绩按考试对齐；缺考/未录入处断开折线，避免误读为连续。
        std::ostringstream segment;
        bool hasSegmentPoint = false;
        for (size_t i = 0; i < studentTrend->points.size(); ++i)
        {
            const TrendPoint &p = studentTrend->points[i];
            std::map<std::string, size_t>::const_iterator it =
                indexOf.find(p.examId);
            if (it == indexOf.end())
                continue;
            size_t index = it->second;
            double x = (n == 1) ? (left + right) / 2.0
                                : left + plotWidth * index /
                                      static_cast<double>(n - 1);

            if (!p.hasRecord || p.status != ScoreStatus::Normal)
            {
                if (hasSegmentPoint)
                {
                    svg << "<polyline points=\"" << segment.str()
                        << "\" fill=\"none\" stroke=\"#2f6fed\" stroke-width=\"2.8\"/>\n";
                    segment.str("");
                    hasSegmentPoint = false;
                }
                continue;
            }

            double y = plotBottom - p.score / 100.0 * plotHeight;
            segment << reporthtml::coord(x) << "," << reporthtml::coord(y)
                    << " ";
            hasSegmentPoint = true;

            std::string anchor = "middle";
            double labelX = x;
            if (n > 1 && index == 0)
            {
                anchor = "start";
                labelX = x + 10;
            }
            else if (n > 1 && index + 1 == n)
            {
                anchor = "end";
                labelX = x - 10;
            }
            svg << "<circle cx=\"" << reporthtml::coord(x) << "\" cy=\""
                << reporthtml::coord(y)
                << "\" r=\"5.5\" fill=\"#2f6fed\" stroke=\"#ffffff\" stroke-width=\"2\"/>\n"
                << "<text x=\"" << reporthtml::coord(labelX) << "\" y=\""
                << reporthtml::coord(y + 20) << "\" text-anchor=\"" << anchor
                << "\" font-size=\"12\" fill=\"#1d4fb8\">" << p.score
                << "</text>\n";
        }
        if (hasSegmentPoint)
            svg << "<polyline points=\"" << segment.str()
                << "\" fill=\"none\" stroke=\"#2f6fed\" stroke-width=\"2.8\"/>\n";

        svg << "<line x1=\"70\" y1=\"18\" x2=\"104\" y2=\"18\" stroke=\"#2f6fed\" "
            << "stroke-width=\"3\"/><text x=\"110\" y=\"22\" font-size=\"13\" "
            << "fill=\"#2a3a52\">"
            << escapeHtml(studentTrend->studentName) << " 个人成绩</text>\n";
    }

    svg << "<line x1=\"290\" y1=\"18\" x2=\"324\" y2=\"18\" stroke=\"#e8952e\" "
        << "stroke-width=\"3\" stroke-dasharray=\"7 5\"/><text x=\"330\" y=\"22\" "
        << "font-size=\"13\" fill=\"#2a3a52\">班级平均分</text>\n";
    svg << "<text x=\"18\" y=\"24\" font-size=\"12\" "
        << "fill=\"#6b7a90\">分数</text>\n";
    svg << "</svg>\n";
    return svg.str();
}

} // namespace gradehub
