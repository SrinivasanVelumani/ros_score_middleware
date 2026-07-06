# =============================================================================
# Extend the existing eclipse-score devcontainer with ROS 2 Jazzy
# =============================================================================
FROM ghcr.io/eclipse-score/devcontainer:v1.1.0

# Switch to root for installation steps
USER root

ARG DEBIAN_FRONTEND=noninteractive

# ---------------------------------------------------------------------------
# 1. Locale — ROS 2 requires UTF-8
# ---------------------------------------------------------------------------
RUN apt-get update && apt-get install -y locales \
 && locale-gen en_US en_US.UTF-8 \
 && update-locale LC_ALL=en_US.UTF-8 LANG=en_US.UTF-8 \
 && rm -rf /var/lib/apt/lists/*

ENV LANG=en_US.UTF-8
ENV LC_ALL=en_US.UTF-8

# ---------------------------------------------------------------------------
# 2. Enable Ubuntu Universe repo & install curl
# ---------------------------------------------------------------------------
RUN apt-get update && apt-get install -y \
    software-properties-common \
    curl \
 && add-apt-repository universe \
 && rm -rf /var/lib/apt/lists/*

# ---------------------------------------------------------------------------
# 3. Add ROS 2 apt source (ros-infrastructure/ros-apt-source)
# ---------------------------------------------------------------------------
RUN apt-get update \
 && export ROS_APT_SOURCE_VERSION=$(curl -s \
      https://api.github.com/repos/ros-infrastructure/ros-apt-source/releases/latest \
      | grep -F "tag_name" | awk -F'"' '{print $4}') \
 && curl -L -o /tmp/ros2-apt-source.deb \
      "https://github.com/ros-infrastructure/ros-apt-source/releases/download/${ROS_APT_SOURCE_VERSION}/ros2-apt-source_${ROS_APT_SOURCE_VERSION}.$(. /etc/os-release && echo ${UBUNTU_CODENAME:-${VERSION_CODENAME}})_all.deb" \
 && dpkg -i /tmp/ros2-apt-source.deb \
 && rm /tmp/ros2-apt-source.deb \
 && rm -rf /var/lib/apt/lists/*

# ---------------------------------------------------------------------------
# 4. Install ROS 2 Jazzy (supported on Ubuntu 24.04 Noble)
#    ros-jazzy-ros-base  : no GUI — keeps image lean; change to
#    ros-jazzy-desktop   : if you need RViz / GUI tools
# Avoid running service scripts (dbus/polkit not available in build)
# ---------------------------------------------------------------------------
RUN apt-get update \
 && apt-get install -y \
    -o Dpkg::Options::="--force-confdef" \
    -o Dpkg::Options::="--force-confold" \
    ros-jazzy-ros-base \
    ros-dev-tools \
 && rm -rf /var/lib/apt/lists/*

# ---------------------------------------------------------------------------
# 5. Source ROS 2 for every interactive shell session
# ---------------------------------------------------------------------------
RUN echo "source /opt/ros/jazzy/setup.bash" >> /etc/bash.bashrc

# ---------------------------------------------------------------------------
# 6. Switch back to the non-root user (vscode = default user in base image)
# ---------------------------------------------------------------------------
USER vscode
