在任意蓝图里，比如 Level Blueprint 或 Actor Blueprint：

获取 Subsystem
搜索节点：Get Game Instance Subsystem
Class 选择：GSMQTTSubsystem

绑定事件
从返回的 GSMQTTSubsystem 引脚拉出：

Bind Event to On MQTT Connected
Bind Event to On MQTT Disconnected
Bind Event to On MQTT Message Received
Bind Event to On MQTT Error
可选：Bind Event to On MQTT Reconnecting
连接 MQTT
搜索节点：Connect MQTT 或 ConnectMQTT
Options 使用 Make GSMQTTConnectionOptions：

Host：默认已是 127.0.0.1
Port：默认已是 11883
ClientId：例如 UE_Client_001
Username / Password：填你的 MQTT 账号密码
KeepAliveSeconds：默认 30
ReconnectIntervalSeconds：默认 3
订阅 Topic
连接成功事件 On MQTT Connected 触发后，调用： Subscribe MQTT

TopicFilter：例如 test/topic
QoS：选择 AtMostOnce / AtLeastOnce / ExactlyOnce
接收消息
在 On MQTT Message Received 事件里读取 Message：

Topic
PayloadString
PayloadBytes
QoS
bRetain
PacketId
断开连接
需要停止时调用： Disconnect MQTT

推荐蓝图流程：BeginPlay -> Get GSMQTTSubsystem -> Bind Events -> ConnectMQTT -> OnMQTTConnected -> SubscribeMQTT -> OnMQTTMessageReceived 处理消息。