```mermaid
flowchart LR
    subgraph DEMO["仓库演示支持 · 可替换"]
        A["演示视频回放"]
        B["OpenVINO<br/>五关键点推理"]
        C["模拟电控数据<br/>模式 / 颜色 / 姿态"]
        A --> B
    end
 
    subgraph ROBOT["真实机器人接入 · 使用方实现"]
        D["工业相机驱动"]
        E["自有检测器"]
        F["真实串口与姿态同步"]
        D --> E
    end
 
    subgraph API_IN["稳定输入边界"]
        G["power_rune::RuneInput<br/><br/>原图 · 五关键点<br/>时间戳 · TF Tree<br/>颜色 · 大小符模式"]
    end
 
    subgraph ALGORITHM["本次算法开源主体"]
        H["src/core/algorithm/power_rune<br/><br/>观测精修 · 三维重建<br/>运动估计 · 弹道预测<br/>火控决策"]
    end
 
    subgraph API_OUT["稳定输出边界"]
        I["power_rune::RuneSendData<br/><br/>yaw · pitch<br/>found · fire · mode"]
    end
 
    subgraph CONSUMER["输出使用方"]
        J["模拟发送与 GUI"]
        K["真实云台与发射控制器"]
    end
 
    B --> G
    C --> G
    E --> G
    F --> G
    G --> H
    H --> I
    I --> J
    I --> K
 
    classDef demo fill:#F8FAFC,stroke:#94A3B8,color:#334155;
    classDef external fill:#FFF7ED,stroke:#F97316,color:#7C2D12;
    classDef api fill:#F5F3FF,stroke:#7C3AED,color:#4C1D95,stroke-width:1.5px;
    classDef core fill:#EFF6FF,stroke:#2563EB,color:#172554,stroke-width:2px;
    classDef consumer fill:#ECFDF5,stroke:#059669,color:#064E3B;
 
    class A,B,C,J demo;
    class D,E,F,K external;
    class G,I api;
    class H core;
