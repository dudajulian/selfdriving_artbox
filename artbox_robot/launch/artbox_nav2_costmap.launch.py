from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description() -> LaunchDescription:
    use_sim_time = LaunchConfiguration('use_sim_time')
    params_file = PathJoinSubstitution(
        [FindPackageShare('artbox_robot'), 'config', 'nav2_costmap.yaml']
    )

    return LaunchDescription(
        [
            DeclareLaunchArgument(
                'use_sim_time',
                default_value='false',
                description='Use simulation clock if true.',
            ),
            Node(
                package='nav2_costmap_2d',
                executable='nav2_costmap_2d',
                name='costmap',
                output='screen',
                parameters=[params_file, {'use_sim_time': use_sim_time}],
            ),
            Node(
                package='nav2_lifecycle_manager',
                executable='lifecycle_manager',
                name='lifecycle_manager_costmap',
                namespace='costmap',
                output='screen',
                parameters=[params_file, {'use_sim_time': use_sim_time}],
            ),
        ]
    )
