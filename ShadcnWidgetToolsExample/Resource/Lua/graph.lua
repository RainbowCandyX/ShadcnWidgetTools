-- 关系图：节点与连线、布局切换、路径高亮与增量更新
local window = shad.Window.new()
window.windowTitle = "Lua 关系图"
window:resize(900, 620)

local root = shad.VBox.new(window)
root:setContentsMargins(24, 16, 24, 24)
root.spacing = 12

local graph = shad.GraphView.new()
graph.pathAnimated = true

-- 节点：id、虚拟地址、图标（ShadIconType::IconName 的数值）
local hosts = {
    {"gateway", "10.0.0.1", 0xE3BF},
    {"shanghai", "10.0.0.2", 0xE153},
    {"hongkong", "10.0.0.3", 0xE153},
    {"guangzhou", "10.0.0.4", 0xE153},
    {"laptop", "10.0.0.5", 0xE1CD},
    {"frankfurt", "10.0.0.6", 0xE088},
    {"tokyo", "10.0.0.7", 0xE153},
}

-- 连线：两端的 id 与延迟（毫秒）
local links = {
    {"gateway", "shanghai", 7},
    {"gateway", "hongkong", 3},
    {"gateway", "guangzhou", 7},
    {"gateway", "laptop", 134},
    {"gateway", "frankfurt", 306},
    {"gateway", "tokyo", 48},
    {"shanghai", "hongkong", 26},
    {"shanghai", "tokyo", 38},
    {"hongkong", "tokyo", 52},
    {"hongkong", "laptop", 161},
    {"frankfurt", "laptop", 95},
    {"tokyo", "frankfurt", 240},
}

-- 邻接表，用来计算最短路径
local adjacency = {}

local function latencyColor(latency)
    if latency < 50 then
        return shad.ThemeType.Chart2
    end
    if latency < 150 then
        return shad.ThemeType.Chart3
    end
    return shad.ThemeType.Chart5
end

local function addHost(id, address, icon)
    local node = graph:addNode(id, id)
    node.description = address
    node.color = shad.ThemeType.Secondary
    node:setIcon(icon)
    adjacency[id] = adjacency[id] or {}
    return node
end

-- 延迟越高连线越长，取对数避免高延迟的连线把图撑得太开
local function addLink(from, to, latency)
    local edge = graph:addEdge(from, to)
    edge.label = latency .. " ms"
    edge.color = latencyColor(latency)
    edge.weight = 0.7 + math.log(latency) / math.log(10) / 3
    table.insert(adjacency[from], to)
    table.insert(adjacency[to], from)
end

-- beginUpdate 与 endUpdate 之间的修改合并成一次布局
graph:beginUpdate()
for _, host in ipairs(hosts) do
    addHost(host[1], host[2], host[3])
end
for _, link in ipairs(links) do
    addLink(link[1], link[2], link[3])
end
local gateway = graph:node("gateway")
gateway.color = shad.ThemeType.Primary
gateway.badgeText = "本机"
graph:node("guangzhou").borderStyle = shad.GraphType.Dashed
graph.centerNode = "gateway"
graph:endUpdate()

-- 广度优先搜索，返回从 from 到 to 经过的节点 id
local function shortestPath(from, to)
    local previous = {[from] = false}
    local queue = {from}
    local head = 1
    while head <= #queue and previous[to] == nil do
        local current = queue[head]
        head = head + 1
        for _, neighbor in ipairs(adjacency[current] or {}) do
            if previous[neighbor] == nil then
                previous[neighbor] = current
                queue[#queue + 1] = neighbor
            end
        end
    end
    local path = {}
    if previous[to] == nil then
        return path
    end
    local current = to
    while current do
        table.insert(path, 1, current)
        current = previous[current]
    end
    return path
end

local layouts = shad.Segmented.new()
layouts:addItem("力导向")
layouts:addItem("径向")
layouts:addItem("圆形")
local addButton = shad.Button.new("添加节点")
local relayoutButton = shad.Button.new("重新布局")
relayoutButton.variant = shad.ButtonType.Outline
local clearButton = shad.Button.new("清除高亮")
clearButton.variant = shad.ButtonType.Outline
local row = shad.HBox.new()
row:addWidget(layouts)
row:addWidget(addButton)
row:addWidget(relayoutButton)
row:addWidget(clearButton)
row:addStretch(1)
root:addLayout(row)
root:addWidget(graph, 1)

local status = shad.Label.new("点击节点，高亮从 gateway 到它的最短路径")
status.colorRole = shad.ThemeType.MutedForeground
root:addWidget(status)

local modes = {shad.GraphType.ForceDirected, shad.GraphType.Radial, shad.GraphType.Circular}
layouts:on("currentIndexChanged", function(index)
    graph.layoutMode = modes[index + 1]
end)

-- 新节点连到一个已有节点上，已有节点保持位置
local counter = 0
addButton:on("clicked", function()
    counter = counter + 1
    local nodes = graph:nodes()
    local neighbor = nodes[counter % #nodes + 1].id
    local id = "node-" .. counter
    graph:beginUpdate()
    addHost(id, "10.0.1." .. counter, 0xE11D)
    addLink(id, neighbor, 20 + counter * 15)
    graph:endUpdate()
    print("添加了 " .. id .. "，连到 " .. neighbor)
end)

relayoutButton:on("clicked", function()
    graph:relayout()
end)

clearButton:on("clicked", function()
    graph:setHighlightedPath({})
    graph.selectedNode = ""
    status.text = "点击节点，高亮从 gateway 到它的最短路径"
end)

graph:on("nodeClicked", function(id)
    local path = shortestPath("gateway", id)
    graph:setHighlightedPath(path)
    status.text = "路径：" .. table.concat(path, " → ")
end)

graph:on("nodeDoubleClicked", function(id)
    print("双击了节点 " .. id)
end)

graph:on("edgeClicked", function(sourceId, targetId)
    print("点击了 " .. sourceId .. " 与 " .. targetId .. " 之间的连线：" .. graph:edge(sourceId, targetId).label)
end)

window:show()
