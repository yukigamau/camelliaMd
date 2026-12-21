# 山茶花观察簿 · 雨停以后

**07:20**　雨滴悬在 *第三片花瓣* 的尖端。记录编号 `CAM-01`。

> 原以为花是昨夜开的。翻出昨天的照片，才发现那抹红早就藏在两片叶子之间。

- [x] 选一枝朝东的山茶，记下十个花苞的位置
- [ ] 傍晚回到同一个角度，看看那滴水还在不在

十个花苞里有四朵已经开放。把开放比例记作 $p=4/10$，还剩六朵要等。

$$
p=\frac{n_{\mathrm{open}}}{n_{\mathrm{total}}}=\frac{4}{10}=40\%
$$

```mermaid
flowchart LR
    A[清晨数花苞] --> B[午后记花色]
    B --> C[日落前复查]
```

## 把观察写成函数
```cpp
double bloom(int open, int total) { return total ? 100.0 * open / total : 0.0; }
```

```python
def bloom(opened, total):
    return 100 * opened / total if total else 0
```

```javascript
const bloom = (opened, total) => total ? 100 * opened / total : 0;
```

## 午后 · 一枝花的三种颜色

花心是暖的，叶背偏冷。把取色器移到花瓣边缘，得到一小片接近纸白的粉。

| 取色位置 | 色值 | 观察 |
| :--- | :--- | :--- |
| 花瓣 | #F486A5 | 正午逆光，边缘透亮 |
| 叶背 | #407561 | 水珠沿着叶脉滑落 |
| 花蕊 | #E9B44C | 蜜蜂刚刚来过 |

点进任意单元格，按 **Tab** 换格，按 **Enter** 加一行。试试给落下的花瓣添一种颜色。

### 两次复查

①14:30　~~又开了一朵~~　看错了，是玻璃里的倒影。

② 17:10　这一次确实多了一朵。十个花苞已经开了一半。

<table>
  <caption>同一枝山茶 · 示范记录</caption>
  <thead><tr><th>时刻</th><th>开放数</th><th>备注</th></tr></thead>
  <tbody>
    <tr><td>07:20</td><td>4</td><td><b>雨刚停</b></td></tr>
    <tr><td>17:10</td><td>5</td><td><i>晚霞落在叶面上</i></td></tr>
  </tbody>
</table>

## 傍晚 · 留给明天

露珠里的水写作 H<sub>2</sub>O。今天最后一条记录&#9;花苞 &#9316; 已开。

1. 按 **Ctrl + F** 搜索“倒影”，找回那次误读。
2. 按 **Ctrl + /** 查看这份观察簿的 Markdown，再按一次回到预览。
3. 在左侧大纲跳回清晨，勾掉第二项任务。想留下自己的记录，可以另存为副本。

> ChatGPT神力——来自龙娘的自豪
