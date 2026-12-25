#include <gtest/gtest.h>

#include <array>
#include <vector>

#include "data/dataView.h"

TEST(DataViewTest, ConstructorAndAccessorsHandleScalar1DAnd2DViews)
{
    std::vector<int> values{10, 20, 30, 40};
    int scalarValue = 42;

    Data::DataView scalarView(&scalarValue, Data::DataType::type<int>());
    ASSERT_NO_THROW(Data::DataView(&scalarValue, Data::DataType::type<int>()));
    EXPECT_EQ(scalarView.getRank(), 0u);
    EXPECT_EQ(scalarView.getElementType(), typeid(int));
    EXPECT_EQ(scalarView.getElementSize(), sizeof(int));
    EXPECT_TRUE(scalarView);

    const int& scalarRead = scalarView.getScalar<int>();
    EXPECT_EQ(scalarRead, 42);

    Data::DataView oneDView(values.data(), Data::DataType::type<int>({values.size()}));
    ASSERT_NO_THROW(Data::DataView(values.data(), Data::DataType::type<int>({values.size()})));
    EXPECT_EQ(oneDView.getRank(), 1u);
    EXPECT_EQ(oneDView.getDimensions()[0], static_cast<size_t>(values.size()));
    EXPECT_EQ(oneDView.getStrides()[0], 1u);
    EXPECT_TRUE(oneDView);

    std::shared_ptr<const int[]> oneDPtr = nullptr;
    ASSERT_NO_THROW(oneDPtr = oneDView.getData<int>());
    ASSERT_NE(oneDPtr, nullptr);
    for (size_t i = 0; i < values.size(); i++) {
        EXPECT_EQ(oneDPtr[i], values[i]);
    }

    int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
    Data::DataView twoDView(matrix, Data::DataType::type<int>({2, 3}));
    ASSERT_NO_THROW(Data::DataView(matrix, Data::DataType::type<int>({2, 3})));
    EXPECT_EQ(twoDView.getRank(), 2u);
    EXPECT_EQ(twoDView.getDimensions()[0], 2u);
    EXPECT_EQ(twoDView.getDimensions()[1], 3u);
    EXPECT_EQ(twoDView.getStrides()[0], 3u);
    EXPECT_EQ(twoDView.getStrides()[1], 1u);

    std::shared_ptr<const int[]> twoDPtr = nullptr;
    ASSERT_NO_THROW(twoDPtr = twoDView.getData<int>());
    ASSERT_NE(twoDPtr, nullptr);
    EXPECT_EQ(twoDPtr[0], 1);
    EXPECT_EQ(twoDPtr[1], 2);
    EXPECT_EQ(twoDPtr[2], 3);
    EXPECT_EQ(twoDPtr[3], 4);
    EXPECT_EQ(twoDPtr[4], 5);
    EXPECT_EQ(twoDPtr[5], 6);

    Data::DataView nullScalar(nullptr, Data::DataType::type<int>());
    ASSERT_THROW(nullScalar.getScalar<int>(), std::runtime_error);

    ASSERT_THROW(scalarView.getScalar<double>(), std::runtime_error);
    ASSERT_THROW(oneDView.getData<double>(), std::runtime_error);
    ASSERT_THROW(scalarView.getData<double>(), std::runtime_error);
    ASSERT_NO_THROW(oneDView.getScalar<int>());
}

TEST(DataViewTest, ConstructorFromScalarInfersType)
{
    int scalarValue = 42;
    Data::DataView scalarView(&scalarValue, Data::DataType::type<int>());

    EXPECT_EQ(scalarView.getRank(), 0u);
    EXPECT_EQ(scalarView.getElementType(), typeid(int));

    EXPECT_EQ(scalarView.getScalar<int>(), 42);

    int oneDValues[4] = {10, 20, 30, 40};
    Data::DataView oneDView(oneDValues, Data::DataType::type<int>({4}));

    EXPECT_EQ(oneDView.getRank(), 1u);
    EXPECT_EQ(oneDView.getDimensions()[0], 4u);
    EXPECT_EQ(oneDView.getElementType(), typeid(int));

    std::shared_ptr<const int[]> oneDPtr = oneDView.getData<int>();
    ASSERT_NE(oneDPtr, nullptr);
    EXPECT_EQ(oneDPtr[0], 10);
    EXPECT_EQ(oneDPtr[1], 20);
    EXPECT_EQ(oneDPtr[2], 30);
    EXPECT_EQ(oneDPtr[3], 40);

    int twoDValues[2][3] = {{1, 2, 3}, {4, 5, 6}};
    Data::DataView twoDView(twoDValues, Data::DataType::type<int>({2, 3}));

    EXPECT_EQ(twoDView.getRank(), 2u);
    EXPECT_EQ(twoDView.getDimensions()[0], 2u);
    EXPECT_EQ(twoDView.getDimensions()[1], 3u);
    EXPECT_EQ(twoDView.getElementType(), typeid(int));

    std::shared_ptr<const int[]> twoDPtr = twoDView.getData<int>();
    ASSERT_NE(twoDPtr, nullptr);
    EXPECT_EQ(twoDPtr[0], 1);
    EXPECT_EQ(twoDPtr[1], 2);
    EXPECT_EQ(twoDPtr[2], 3);
    EXPECT_EQ(twoDPtr[3], 4);
    EXPECT_EQ(twoDPtr[4], 5);
    EXPECT_EQ(twoDPtr[5], 6);
}

TEST(DataViewTest, GetScalarAtAndGetSubViewSupportValidAndInvalidAddresses)
{
    int source[3][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
    Data::DataView view(source, Data::DataType::type<int>({3, 4}));

    EXPECT_EQ(view.getScalarAt<int>(0), 0);
    EXPECT_EQ(view.getScalarAt<int>(3), 3);
    EXPECT_EQ(view.getScalarAt<int>(4), 4);
    EXPECT_EQ(view.getScalarAt<int>(7), 7);
    EXPECT_EQ(view.getScalarAt<int>(11), 11);
    ASSERT_THROW(view.getScalarAt<int>(12), std::out_of_range);

    Data::DataView oneDView(source[0], Data::DataType::type<int>({4}));
    Data::DataView validOneDSubView;
    ASSERT_NO_THROW(validOneDSubView = oneDView.getSubView(Data::DataType::type<int>({2}), 1));
    std::shared_ptr<const int[]> validOneDSubPtr = nullptr;
    ASSERT_NO_THROW(validOneDSubPtr = validOneDSubView.getData<int>());
    ASSERT_NE(validOneDSubPtr, nullptr);
    EXPECT_EQ(validOneDSubPtr[0], 1);
    EXPECT_EQ(validOneDSubPtr[1], 2);

    ASSERT_THROW(oneDView.getSubView(Data::DataType::type<int>({4}), 1), std::out_of_range);

    Data::DataView validTwoDSubView;
    ASSERT_NO_THROW(validTwoDSubView = view.getSubView(Data::DataType::type<int>({2, 2}), 1));
    std::shared_ptr<const int[]> validTwoDSubPtr = nullptr;
    ASSERT_NO_THROW(validTwoDSubPtr = validTwoDSubView.getData<int>());
    ASSERT_NE(validTwoDSubPtr, nullptr);
    EXPECT_EQ(validTwoDSubPtr[0], 1);
    EXPECT_EQ(validTwoDSubPtr[1], 2);
    EXPECT_EQ(validTwoDSubPtr[2], 5);
    EXPECT_EQ(validTwoDSubPtr[3], 6);

    ASSERT_THROW(view.getSubView(Data::DataType::type<int>({2, 3}), 2), std::out_of_range);
}

TEST(DataViewTest, equality) {
    int source[3][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
    Data::DataView view(source, Data::DataType::type<int>({3, 4}));
    ASSERT_TRUE(view == view) << "Same view should be equal";

    Data::DataView view2(source, Data::DataType::type<int>({3, 4}));
    ASSERT_TRUE(view == view2) << "views should be equal";

    Data::DataView view3(source, Data::DataType::type<double>({3, 4}));
    ASSERT_TRUE(view != view3) << "views should not be equal";

    int source2[3][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
    Data::DataView view4(source2, Data::DataType::type<int>({3, 4}));
    ASSERT_TRUE(view != view4) << "views should not be equal";
}

TEST(DataViewTest, multiSubView) 
{
    int source[28][28];
    
    for (size_t idx0 = 0; idx0 < 28; idx0 ++){
        for (size_t idx1 = 0; idx1 < 28; idx1 ++){
            source[idx0][idx1] = idx0 * 28 + idx1;
        }
    }
    Data::DataView view(source, Data::DataType::type<int>({28, 28}));
    Data::DataView subView = view.getSubView(Data::DataType::type<int>({14, 14}), 28 * 7 + 7);
    std::shared_ptr<const int[]> subViewData = subView.getData<int>();
    for (size_t idx0 = 0; idx0 < 14; idx0 ++){
        for (size_t idx1 = 0; idx1 < 14; idx1 ++){
            EXPECT_EQ(subViewData[idx0 * 14 + idx1], (idx0 + 7) * 28 + (idx1 + 7));
        }
    }

    
    Data::DataView subSubView = subView.getSubView(Data::DataType::type<int>({3, 3}), 30);
    std::shared_ptr<const int[]> subSubViewData = subSubView.getData<int>();
    for (size_t idx0 = 0; idx0 < 3; idx0 ++){
        for (size_t idx1 = 0; idx1 < 3; idx1 ++){
            EXPECT_EQ(subSubViewData[idx0 * 3 + idx1], (idx0 + 9) * 28 + (idx1 + 9));
        }
    }
}

TEST(DataViewTest, CanFitCoversEveryRankAndTypeCombination)
{
    int scalarValue = 42;
    std::vector<int> oneD{10, 20, 30, 40, 50};
    int twoD[2][3] = {{1, 2, 3}, {4, 5, 6}};

    Data::DataView scalarView(&scalarValue, Data::DataType::type<int>());
    Data::DataView oneDView(oneD.data(), Data::DataType::type<int>({oneD.size()}));
    Data::DataView twoDView(twoD, Data::DataType::type<int>({2, 3}));

    EXPECT_FALSE(scalarView.canFit(Data::DataType(), 0)) << "The type is not set";
    EXPECT_TRUE(scalarView.canFit(Data::DataType::type<int>(), 0));
    EXPECT_FALSE(scalarView.canFit(Data::DataType::type<int>({1}), 0));
    EXPECT_FALSE(scalarView.canFit(Data::DataType::type<int>({1, 1}), 0));
    EXPECT_FALSE(scalarView.canFit(Data::DataType::type<double>({1}), 0));

    EXPECT_TRUE(oneDView.canFit(Data::DataType::type<int>(), 0));
    EXPECT_TRUE(oneDView.canFit(Data::DataType::type<int>(), 2));
    EXPECT_FALSE(oneDView.canFit(Data::DataType::type<int>(), 5));
    EXPECT_TRUE(oneDView.canFit(Data::DataType::type<int>({2}), 1));
    EXPECT_TRUE(oneDView.canFit(Data::DataType::type<int>({3}), 2));
    EXPECT_FALSE(oneDView.canFit(Data::DataType::type<int>({4}), 2));
    EXPECT_FALSE(oneDView.canFit(Data::DataType::type<int>({1, 2}), 0));
    EXPECT_FALSE(oneDView.canFit(Data::DataType::type<double>({2}), 0));

    EXPECT_TRUE(twoDView.canFit(Data::DataType::type<int>(), 0));
    EXPECT_TRUE(twoDView.canFit(Data::DataType::type<int>(), 5));
    EXPECT_FALSE(twoDView.canFit(Data::DataType::type<int>(), 6));
    EXPECT_TRUE(twoDView.canFit(Data::DataType::type<int>({2}), 1));
    EXPECT_TRUE(twoDView.canFit(Data::DataType::type<int>({3}), 3));
    EXPECT_FALSE(twoDView.canFit(Data::DataType::type<int>({3}), 1));
    EXPECT_TRUE(twoDView.canFit(Data::DataType::type<int>({1, 2}), 1));
    EXPECT_TRUE(twoDView.canFit(Data::DataType::type<int>({2, 2}), 0));
    EXPECT_FALSE(twoDView.canFit(Data::DataType::type<int>({2, 2}), 2));
    EXPECT_FALSE(twoDView.canFit(Data::DataType::type<double>({1, 2}), 0));

    Data::DataView wrongView(nullptr, Data::DataType());
    Data::DataType wrongType;
    EXPECT_FALSE(scalarView.canFit(wrongType, 0));
    EXPECT_FALSE(wrongView.canFit(Data::DataType::type<int>(), 0));
}

TEST(DataViewTest, getDataAndSubViewPreserveExactElementValuesAcrossRanks)
{
    std::vector<int> oneD{11, 22, 33, 44, 55};
    Data::DataView oneDView(oneD.data(), Data::DataType::type<int>({oneD.size()}));

    std::shared_ptr<const int[]> oneDPtr = nullptr;
    ASSERT_NO_THROW(oneDPtr = oneDView.getData<int>());
    ASSERT_NE(oneDPtr, nullptr);
    EXPECT_EQ(oneDPtr[0], 11);
    EXPECT_EQ(oneDPtr[2], 33);
    EXPECT_EQ(oneDPtr[4], 55);

    Data::DataView oneDSubView;
    ASSERT_NO_THROW(oneDSubView = oneDView.getSubView(Data::DataType::type<int>({3}), 1));
    std::shared_ptr<const int[]> oneDSubPtr = nullptr;
    ASSERT_NO_THROW(oneDSubPtr = oneDSubView.getData<int>());
    ASSERT_NE(oneDSubPtr, nullptr);
    EXPECT_EQ(oneDSubPtr[0], 22);
    EXPECT_EQ(oneDSubPtr[1], 33);
    EXPECT_EQ(oneDSubPtr[2], 44);

    int matrix[3][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
    Data::DataView twoDView(matrix, Data::DataType::type<int>({3, 4}));

    std::shared_ptr<const int[]> twoDPtr = nullptr;
    ASSERT_NO_THROW(twoDPtr = twoDView.getData<int>());
    ASSERT_NE(twoDPtr, nullptr);
    EXPECT_EQ(twoDPtr[0], 0);
    EXPECT_EQ(twoDPtr[1], 1);
    EXPECT_EQ(twoDPtr[4], 4);
    EXPECT_EQ(twoDPtr[7], 7);
    EXPECT_EQ(twoDPtr[11], 11);

    Data::DataView twoDSubView;
    ASSERT_NO_THROW(twoDSubView = twoDView.getSubView(Data::DataType::type<int>({2, 3}), 5));
    std::shared_ptr<const int[]> twoDSubPtr = nullptr;
    ASSERT_NO_THROW(twoDSubPtr = twoDSubView.getData<int>());
    ASSERT_NE(twoDSubPtr, nullptr);
    EXPECT_EQ(twoDSubPtr[0], 5);
    EXPECT_EQ(twoDSubPtr[1], 6);
    EXPECT_EQ(twoDSubPtr[2], 7);
    EXPECT_EQ(twoDSubPtr[3], 9);
    EXPECT_EQ(twoDSubPtr[4], 10);
    EXPECT_EQ(twoDSubPtr[5], 11);

    ASSERT_THROW(twoDView.getSubView(Data::DataType::type<int>({2, 3}), 10), std::out_of_range);
}

TEST(DataViewTest, BinaryCompatibilityAndTypeMismatchAreRejected)
{
    std::vector<int> ints{10, 20, 30, 40};
    std::vector<double> doubles{1.0, 2.0, 3.0, 4.0};
    Data::DataView intView(ints.data(), Data::DataType::type<int>({ints.size()}));
    Data::DataView doubleView(doubles.data(), Data::DataType::type<double>({doubles.size()}));

    EXPECT_TRUE(intView.canFit(Data::DataType::type<int>({2}), 0));
    EXPECT_TRUE(intView.canFit(Data::DataType::type<int>({2}), 2));
    EXPECT_FALSE(intView.canFit(Data::DataType::type<double>({2}), 0));
    EXPECT_FALSE(intView.canFit(Data::DataType::type<int>({1, 2}), 0));
    EXPECT_FALSE(doubleView.canFit(Data::DataType::type<int>({2}), 0));

    ASSERT_THROW(intView.getSubView(Data::DataType::type<double>({2}), 0), std::out_of_range);
    ASSERT_THROW(intView.getSubView(Data::DataType::type<int>({1, 2}), 0), std::out_of_range);
}


TEST(DataViewTest, ToStringContainsViewAndTypeInformation)
{
    int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
    Data::DataView view(matrix, Data::DataType::type<int>({2, 3}));

    const std::string text = view.toString();
    EXPECT_NE(text.find("DataView{"), std::string::npos);
    EXPECT_NE(text.find("DataType{"), std::string::npos);
    EXPECT_NE(text.find("rank=2"), std::string::npos);
    EXPECT_NE(text.find("dimensions=[2, 3]"), std::string::npos);
    EXPECT_NE(text.find("strides=[3, 1]"), std::string::npos);
    ASSERT_NO_THROW(std::cout<<view<<std::endl);
}

TEST(DataViewTest, hash)
{
    int values1[] = {1, 2, 3, 4};
    int values2[] = {1, 2, 3, 4};
    int values3[] = {1, 2, 3, 5};

    Data::DataView view1(
        values1,
        Data::DataType::type<int>({4}));

    Data::DataView view2(
        values2,
        Data::DataType::type<int>({4}));

    Data::DataView view3(
        values3,
        Data::DataType::type<int>({4}));

    EXPECT_EQ(view1.hash(), view2.hash());
    EXPECT_NE(view1.hash(), view3.hash());

    int matrix1[2][3] = {
        {1, 2, 3},
        {4, 5, 6}
    };

    int matrix2[2][3] = {
        {1, 2, 3},
        {4, 5, 6}
    };

    Data::DataView matrixView1(
        matrix1,
        Data::DataType::type<int>({2, 3}));

    Data::DataView matrixView2(
        matrix2,
        Data::DataType::type<int>({2, 3}));

    EXPECT_EQ(matrixView1.hash(), matrixView2.hash());

    matrix2[1][1] = 99;

    EXPECT_NE(matrixView1.hash(), matrixView2.hash());
}

TEST(DataViewTest, combinedHash)
{
    int values1[] = {1, 2, 3};
    int values2[] = {4, 5, 6};
    int values3[] = {7, 8, 9};

    Data::DataView view1(values1,  Data::DataType::type<int>({3}));
    Data::DataView view2(values2, Data::DataType::type<int>({3}));
    Data::DataView view3(values3, Data::DataType::type<int>({3}));

    const std::vector<Data::DataView> views1 = {view1,view2};
    const std::vector<Data::DataView> views2 = {view1,view2};
    const std::vector<Data::DataView> views3 = {view1,view3};
    const std::vector<Data::DataView> reversedViews = {view2,view1};

    EXPECT_EQ(
        Data::DataView::getCombinedHash(views1),
        Data::DataView::getCombinedHash(views2));

    EXPECT_NE(
        Data::DataView::getCombinedHash(views1),
        Data::DataView::getCombinedHash(views3));

    EXPECT_NE(
        Data::DataView::getCombinedHash(views1),
        Data::DataView::getCombinedHash(reversedViews));
}

TEST(DataViewTest, deepClone)
{
    std::vector<int> values{10, 20, 30, 40};

    Data::DataView view(
        values.data(),
        Data::DataType::type<int>({values.size()}));

    auto [storage, cloneView] = view.deepClone();
    const auto& type = view.getType();

    ASSERT_NE(storage, nullptr);

    EXPECT_EQ(type.rank, view.getRank());
    EXPECT_EQ(type.dimensions, view.getDimensions());
    EXPECT_EQ(type.elementType, &typeid(int));
    EXPECT_EQ(type.elementSize, sizeof(int));
    EXPECT_EQ(type.strides, view.getStrides());

    const int* clonedData =
        reinterpret_cast<const int*>(storage.get());

    for (size_t i = 0; i < values.size(); i++) {
        EXPECT_EQ(clonedData[i], values[i]);
    }

    // The clone owns independent memory.
    values[0] = 999;

    EXPECT_EQ(clonedData[0], 10);
}

TEST(DataViewTest, deepClonePreserves2DSourceLayout)
{
    int source[4][5];

    for (size_t row = 0; row < 4; row++) {
        for (size_t col = 0; col < 5; col++) {
            source[row][col] = static_cast<int>(row * 5 + col);
        }
    }

    Data::DataView view(
        source,
        Data::DataType::type<int>({4, 5}));

    Data::DataView subView =
        view.getSubView(
            Data::DataType::type<int>({2, 2}),
            6);

    auto [storage, clonedView] = subView.deepClone();
    const auto& type = clonedView.getType();

    ASSERT_NE(storage, nullptr);

    EXPECT_EQ(type.rank, subView.getRank());
    EXPECT_EQ(type.dimensions, subView.getDimensions());
    EXPECT_EQ(type.strides, subView.getStrides()) << "The clone keeps the layout of the window.";
    EXPECT_EQ(type.elementType, &typeid(int));
    EXPECT_EQ(type.elementSize, sizeof(int));

        

    std::shared_ptr<const int[]> clonedData = clonedView.getData<int>();

    ASSERT_NE(clonedData, nullptr);
    EXPECT_EQ(clonedData[0], 6);
    EXPECT_EQ(clonedData[1], 7);
    EXPECT_EQ(clonedData[2], 11);
    EXPECT_EQ(clonedData[3], 12);

    // Change the original source.
    source[1][1] = 999;

    // A fresh getData() from the original view sees the change.
    std::shared_ptr<const int[]> originalData = subView.getData<int>();

    ASSERT_NE(originalData, nullptr);
    EXPECT_EQ(originalData[0], 999);

    // The clone is independent.
    EXPECT_EQ(clonedData[0], 6);
    EXPECT_EQ(clonedData[1], 7);
    EXPECT_EQ(clonedData[2], 11);
    EXPECT_EQ(clonedData[3], 12);
}

TEST(DataViewTest, hashOfAWindow)
{
    int matrix[3][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}};
    int copy[2][2] = {{4, 5}, {7, 8}};
    const Data::DataView window = Data::DataView(matrix, Data::DataType::type<int>({3, 3})).getSubView(Data::DataType::type<int>({2, 2}), 4);
    EXPECT_EQ(window.hash(), Data::DataView(copy, Data::DataType::type<int>({2, 2})).hash()) << "The hash does not depend on the layout";
}

TEST(DataViewTest, getFittingAddress)
{
    // A 2x2 window has four positions in a 3x3 matrix: the elements 0, 1, 3 and 4.
    int matrix[3][3] = {};
    const Data::DataView view(matrix, Data::DataType::type<int>({3, 3}));
    EXPECT_EQ(view.getType().getFittingAddress(Data::DataType::type<int>({2, 2}), 2), 3U);
    EXPECT_EQ(view.getType().getFittingAddress(Data::DataType::type<int>({2, 2}), 7), 4U) << "Too high locations start again from the first position";
}

TEST(DataViewTest, hashOfABigArray)
{
    std::vector<double> values(10, 1.0);
    const Data::DataView view(values.data(), Data::DataType::type<double>({10}));
    const size_t hash = view.hash();
    EXPECT_EQ(view.hash(), hash);
    values[2] = 2.0;
    EXPECT_NE(view.hash(), hash);
}
