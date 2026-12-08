#include "buff_module/detector.hpp"
#include "utility/benchmark.hpp"
#include "utility/visulazation.hpp"
#include <iostream>
#include <yaml-cpp/yaml.h>

using namespace rune;

int main() {
    YAML::Node config_yaml = YAML::LoadFile("config/test/detector.yaml");

    // std::string detector_module = config["mode"]["detector"].as<std::string>();
    // std::string input_module = config["mode"]["camera"].as<std::string>();
    //TODO 这里应该由编译决定？
    std::string cam_path = config_yaml["video"].as<std::string>(); //cam or video
    config = config_yaml["config"].as<rune::Config>();

    cv::VideoCapture cap(cam_path);
    Detector detector;

    cv::Mat frame;
    if (!cap.isOpened()) {
        std::cerr << "cam_path 错误" << std::endl;
    }

    int frame_cnt = 0;
    while (true) {
        cap >> frame;
        frame_cnt++;
        if (frame.empty()) {
            break;
        }
        Elements elements = detector.detect(frame);
        auto rune_bullseye = elements.bullseyes;
        auto rune_icon = elements.icons;
        if (!rune_bullseye.empty()) {
            // auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            //                      std::chrono::system_clock::now().time_since_epoch()
            // )
            //                      .count();
            std::cout << "检测到了" << frame_cnt << std::endl;
            //@brief 输出到json文件。
            benchmark::target_to_json(elements);
        }

        for (auto target: rune_bullseye) {
            rune::draw::draw_rune_bullseye(frame, target);
        }
        for (auto target: rune_icon) {
            rune::draw::draw_rune_icon(frame, target);
        }

        cv::imshow("Video", frame);
        int delay = 1000 / cap.get(cv::CAP_PROP_FPS);
        int key = cv::waitKey(delay);
        if (key == 27) { //esc 退出
            break;
        } else if (key == 32) {
            if (cv::waitKey(0) == 32) {
                continue;
            }
        }
    }
    cv::waitKey(0);
    cap.release();
    cv::destroyAllWindows();
    return 0;
}